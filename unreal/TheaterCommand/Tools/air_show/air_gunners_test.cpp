// The gunners of the aircraft the shipped recordings do not fly (release 2 pass 4, 22 December 2026; AIR-SCENE.md item
// 110): the three recordings of Content/Data/AirBattles fly B-17s and carrier aircraft only, and a campaign flies each
// country's own bombers.
//
// - Each gunner's window stands where the aircraft's file has his gun (its sockets less the middle of its near shape's
//   box), so his tracers leave his own gun: the Lancaster's mid-upper turret, the plain bomber's dorsal turret, the
//   Nell's two dorsal guns, the Betty's dorsal blister, the Wellington's beam windows, the Stuka's rear gun.
// - A turret that turns all the way round (its arc 0 to 360) bears on the fighters about it and fires: read as an arc of
//   nothing, the Lancaster's mid-upper and the Nell's dorsal turret never fired a round. Flown over a day raid by
//   Lancasters, with the rows as shipped, and over the same raid flown by Nells.
// - Dive bombers in a long line each take their dive down to 600 m before the bomb goes, and leave low: a strike by
//   Helldivers on carriers, one model to an aircraft (data/fleet-us-1944.json).
//
//   air_gunners_test <Content/Models> <lancaster-day.json> <fleet-us-1944.json>

#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s  %s: %s\n", bOk ? "ok  " : "FAIL", What.c_str(), Detail.c_str());
		if (!bOk) ++Bad;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
		return true;
	}

	struct Seat
	{
		const char* Model;  // as the battle names it
		const char* File;   // the file with the sockets
		const char* Window;
		std::vector<std::string> Sockets; // his guns: the window is their middle
	};

	/** A file's sockets' middle, less the middle of its near shape's box. */
	bool Middle(const AirFeed::Json& J, const std::vector<std::string>& Names, AirShow::Vec& Out)
	{
		const std::vector<AirFeed::Json>& P = J["near"]["points"].Items;
		if (P.size() < 3) return false;
		double Lo[3] = { 1e9, 1e9, 1e9 }, Hi[3] = { -1e9, -1e9, -1e9 };
		for (size_t K = 0; K < P.size(); ++K)
		{
			Lo[K % 3] = std::min(Lo[K % 3], P[K].Num());
			Hi[K % 3] = std::max(Hi[K % 3], P[K].Num());
		}
		double Sum[3] = { 0.0, 0.0, 0.0 };
		for (const std::string& Name : Names)
		{
			const AirFeed::Json* At = nullptr;
			for (const AirFeed::Json& Socket : J["sockets"].Items)
				if (Socket["name"].Str("") == Name) At = &Socket["at"];
			if (!At || At->Count() < 3) return false;
			for (size_t I = 0; I < 3; ++I) Sum[I] += At->At(I).Num() / static_cast<double>(Names.size());
		}
		Out = AirShow::Vec(Sum[0] - 0.5 * (Lo[0] + Hi[0]), Sum[1] - 0.5 * (Lo[1] + Hi[1]), Sum[2] - 0.5 * (Lo[2] + Hi[2]));
		return true;
	}

	/** The raid flown as the game ships it: which windows had a fighter in their arc, and which fired. */
	AirShow::Checks Fly(const AirFeed::Recording& Rec)
	{
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetHitRun(true);
		Show.SetGoHome(true);
		Show.SetTightBox(true);
		Show.SetBoxClose(true);
		Show.SetStragFall(true);
		Show.SetEscortOver(true);
		Show.SetBombRun(true);
		Show.SetBoxApart(true);
		Show.Eye = AirShow::Vec(Rec.Board.TargetX, Rec.Board.TargetY - 6000.0, 5000.0);
		size_t Taken = 0;
		auto Next = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships);
		};
		Next();
		if (Taken < Rec.Views.size()) Next();
		double T = Rec.Views.front().Head.T;
		const double End = Rec.Views.back().Head.T;
		while (T < End - 1e-9)
		{
			T = std::min(End, T + 1.0 / 60.0);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) Next();
			Show.Advance(T);
			Show.Effects.clear();
		}
		return Show.Checked();
	}

	void Turrets(const std::string& Who, const AirShow::Checks& Is, const std::vector<std::string>& Want)
	{
		std::string Line;
		bool bAll = true;
		for (const std::string& Window : Want)
		{
			const auto Sees = Is.GunnerSees.find(Window);
			const auto Fires = Is.GunnerFires.find(Window);
			const long Bursts = Fires == Is.GunnerFires.end() ? 0 : Fires->second;
			Line += (Line.empty() ? "" : ", ") + Window + " " + std::to_string(Sees == Is.GunnerSees.end() ? 0 : Sees->second) + " steps with a fighter in his arc, " + std::to_string(Bursts) + " bursts";
			bAll = bAll && Bursts > 0;
		}
		Check(bAll, Who + ": every one of her gunners has fighters in his arc and fires", Line);
		std::string Others;
		for (const auto& Pair : Is.GunnerSees)
			if (std::find(Want.begin(), Want.end(), Pair.first) == Want.end()) Others += " " + Pair.first;
		Check(Others.empty(), Who + ": no gunner at a window she has not", Others.empty() ? "none" : Others);
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: air_gunners_test <Content/Models> <lancaster-day.json> <fleet-us-1944.json>\n");
		return 2;
	}
	const std::string Models = Argv[1];
	const std::vector<Seat> Seats = {
		{ "Lancaster", "LancasterFine", "top", { "turret.3", "turret.4" } },
		{ "Bomber:POL", "BomberFine", "top", { "turret.2" } },
		{ "Nell", "Nell", "top", { "turret.1" } },
		{ "Nell", "Nell", "radio", { "turret.2" } },
		{ "Betty", "Betty", "radio", { "turret.2" } },
		{ "Wellington", "Wellington", "waistR", { "turret.5" } },
		{ "Wellington", "Wellington", "waistL", { "turret.6" } },
		{ "Stuka", "StukaFine", "top", { "turret.1" } },
	};
	std::printf("Each gunner's window at his own gun\n");
	std::string Held;
	AirFeed::Json J;
	for (const Seat& Each : Seats)
	{
		std::string Text, Error;
		if (Held != Each.File)
		{
			J = AirFeed::Json();
			if (!ReadText(Models + "/" + Each.File + ".json", Text) || !AirFeed::Parse(Text, J, Error))
			{
				Check(false, std::string(Each.File) + ".json read", Error);
				continue;
			}
			Held = Each.File;
		}
		AirShow::Vec Gun;
		const bool bSockets = Middle(J, Each.Sockets, Gun);
		const AirShow::Shape Is = AirShow::ShapeOf(Each.Model, false);
		const auto At = Is.Stations.find(Each.Window);
		const double Off = bSockets && At != Is.Stations.end() ? (At->second - Gun).Length() : 1e9;
		char Line[96];
		std::snprintf(Line, sizeof Line, "%.2f m from his gun (at most 0.05)", Off);
		Check(Off <= 0.05, std::string(Each.Model) + "'s " + Each.Window, Line);
	}

	std::printf("Turrets that turn all the way round\n");
	std::string Text, Error;
	AirFeed::Recording Rec;
	if (!ReadText(Argv[2], Text) || !AirFeed::ReadRecording(Text, Rec, Error))
	{
		Check(false, "the Lancasters' raid read", Error);
		return 1;
	}
	// (the nose, the mid-upper and the tail: the windows her loadout of the recording mans)
	Turrets("Lancaster", Fly(Rec), { "nose", "top", "tail" });

	// The same raid flown by Nells, with the G3M2's guns (src/battle/air/guns.ts): a 20 mm at the back of her dorsal, a
	// machine gun in the turret ahead of it that turns all the way round, and one at each side blister.
	auto Hand = [](const char* Kind, const char* Socket, double Rate, double Mv, double Yaw0, double Yaw1, double Pitch0, double Pitch1)
	{
		AirShow::Gun G;
		G.Kind = Kind;
		G.Mount = "hand";
		G.At = { Socket };
		G.Rate = Rate;
		G.Mv = Mv;
		G.bArc = true;
		G.Yaw0 = Yaw0;
		G.Yaw1 = Yaw1;
		G.Pitch0 = Pitch0;
		G.Pitch1 = Pitch1;
		return G;
	};
	AirFeed::Recording Nells = Rec;
	std::string Nation;
	for (AirFeed::Frame& F : Nells.Views)
		for (AirShow::Group& G : F.Groups)
			if (!G.bFighter)
			{
				G.Model = "Nell";
				Nation = G.Nation;
			}
	AirShow::Loadout Guns;
	Guns.Guns = { Hand("cannon20", "turret.2", 520.0, 600.0, 110.0, 250.0, 0.0, 70.0), Hand("rifle", "turret.1", 750.0, 745.0, 0.0, 360.0, 0.0, 70.0),
		Hand("rifle", "turret.3", 750.0, 745.0, 30.0, 150.0, -40.0, 50.0), Hand("rifle", "turret.4", 750.0, 745.0, 210.0, 330.0, -40.0, 50.0) };
	Nells.Board.Guns[Nation + ":bmr"] = Guns;
	Turrets("Nell", Fly(Nells), { "radio", "top", "waistL", "waistR" });

	std::printf("Dive bombers in a long line\n");
	AirFeed::Recording Strike;
	if (!ReadText(Argv[3], Text) || !AirFeed::ReadRecording(Text, Strike, Error)) Check(false, "the Helldivers' strike read", Error);
	else
	{
		const double High = Fly(Strike).LeftLowMost;
		char Line[96];
		std::snprintf(Line, sizeof Line, "%.0f m the highest one flew after her dive (at most 500; none 0)", High);
		Check(High > 0.0 && High <= 500.0, "each dives to 600 m before her bomb goes, and leaves low", Line);
	}

	std::printf(Bad == 0 ? "ALL CHECKS PASSED\n" : "SOME CHECKS FAILED\n");
	return Bad == 0 ? 0 : 1;
}
