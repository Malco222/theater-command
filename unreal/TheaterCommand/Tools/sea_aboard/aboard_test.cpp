// Places for the film camera among a ship's men (Battle/SeaAboard; Tools/sea_aboard/run.sh): every light gun and both rails of
// every finer ship, the places held to her finest model, triangle by triangle, where Battle/SeaAboard itself knows only her
// decks' heights: the camera stands in the open, and the men it is said to show are seen from it, from its first picture to its
// last.
//
//   aboard_test <Content/Models/Ships> NAME...
#include "ships.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

using FreeEye::Vec;
using AboardBench::Dot;
using SeaDirector::Aboard;

namespace
{
	int Checks = 0, Failed = 0;
	void Is(bool bOk, const std::string& What)
	{
		++Checks;
		if (bOk) return;
		++Failed;
		std::printf("  FAILED %s\n", What.c_str());
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) return 2;
	const std::string Ships = Argv[1];
	std::map<std::string, SeaAboard::Faces> All;
	std::string Wrong;
	Is(SeaAboard::ReadFaces(AboardBench::Text(Ships + "/../../Data/SeaAboard.json"), All, Wrong), "Content/Data/SeaAboard.json reads: " + Wrong);
	int Guns = 0, Manned = 0, Placed = 0, Rails = 0, RailsPlaced = 0, Heads = 0, Clear = 0, Tight = 0, Eyes = 0, RailMen = 0, RailClear = 0, Third = 0;
	double Ms = 0.0, Most = 0.0, Seen = 0.0;
	for (int I = 2; I < Argc; ++I)
	{
		AboardBench::Hull Her;
		std::string Why;
		if (!AboardBench::Read(Ships, Argv[I], Her, Why))
		{
			Is(false, std::string(Argv[I]) + " does not read: " + Why);
			continue;
		}
		AboardBench::Steel Hers;
		Is(Hers.Read(Ships, Her) && Hers.Points == Her.Men.NearPoints, Her.Name + ": her crew is of this model");
		SeaAboard::Her Ship;
		Ship.Decks = &Her.Decks;
		Ship.Men = &Her.Men;
		Ship.Guns = &Her.Guns;
		const auto Known = All.find(Her.Name);
		Is(Known != All.end() && Known->second.NearPoints == Hers.Points, Her.Name + ": the baked faces are of this model (bake.sh makes them again)");
		if (Known != All.end()) Ship.Seen = &Known->second;
		int Here = 0, Has = 0;
		for (const ShipGunPlaces::Place& Gun : Her.Guns)
		{
			++Guns;
			SeaAboard::Crew Men;
			if (!SeaAboard::CrewOf(Ship, Gun.N, Men)) continue;
			++Manned;
			++Here;
			Aboard::Stand One;
			const auto Began = std::chrono::steady_clock::now();
			const bool bIs = SeaAboard::ByGun(Ship, Gun.N, Vec{ 0.0, 0.94, 0.34 }, static_cast<unsigned>(Guns), One);
			const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
			Ms += Took;
			Most = std::max(Most, Took);
			if (!bIs) continue;
			++Placed;
			++Has;
			Seen += One.Men;
			for (const Vec& Eye : { One.Eye0, One.Eye1 })
			{
				++Eyes;
				Tight += Hers.Room(Eye) < 0.35 ? 1 : 0;
			}
			Heads += One.Men;
			Clear += std::min(AboardBench::FacesFrom(Ship, Hers, Men, One), One.Men);
			Third += One.Men * 3 >= static_cast<int>(Men.Heads.size()) * 2 ? 1 : 0;
			Is(One.Lens >= 36.0 && One.Lens <= 52.0 && One.Eye0.Finite() && One.Look1.Finite(), Her.Name + " gun " + std::to_string(Gun.N) + ": a picture");
			const double Off = (One.Eye0 - One.Look0).Length();
			Is(Off > 4.0 && Off < 9.5, Her.Name + " gun " + std::to_string(Gun.N) + ": " + std::to_string(Off) + " m off");
		}
		// (her rails: afloat and leaning ten degrees away from the side her men go over)
		int Sides = 0;
		for (const int Side : { 1, -1 })
			for (const double List : { 2.0, 12.0 })
			{
				if (Her.Men.Rails[Side > 0 ? 1 : 0].size() < 6) continue;
				++Rails;
				const double A = -Side * List * 3.14159265 / 180.0; // (that side high)
				Ship.Lies.At = Vec{ 1000.0, 2000.0, -1.0 };
				Ship.Lies.Ahead = Vec{ 0.6, 0.8, 0.0 };
				Ship.Lies.Starboard = Vec{ 0.8 * std::cos(A), -0.6 * std::cos(A), -std::sin(A) };
				Ship.Lies.Up = Vec{ 0.8 * std::sin(A), -0.6 * std::sin(A), std::cos(A) };
				Aboard::Rail One;
				if (!SeaAboard::ByRail(Ship, Side, Vec{ 0.0, 0.94, 0.34 }, 3u, One)) continue;
				++RailsPlaced;
				++Sides;
				const Vec Fore{ 0.6, 0.8, 0.0 }, Out = Vec{ 0.8, -0.6, 0.0 } * static_cast<double>(Side), Rest = Ship.Lies.Point(One.At);
				const auto Own = [&](const Vec& P) { const Vec D = P - Ship.Lies.At; return Vec{ Dot(D, Ship.Lies.Ahead), Dot(D, Ship.Lies.Starboard), Dot(D, Ship.Lies.Up) }; };
				for (const double U : { 0.0, 1.0 })
				{
					const Vec Eye = Own(Rest + Fore * (U > 0.5 ? One.Fore1 : One.Fore0) + Out * (U > 0.5 ? One.Out1 : One.Out0) + Vec{ 0.0, 0.0, U > 0.5 ? One.Up1 : One.Up0 });
					++Eyes;
					Tight += Hers.Room(Eye) < 0.35 ? 1 : 0;
					for (const ShipCrew::RailPlace& R : Her.Men.Rails[Side > 0 ? 1 : 0])
					{
						const double Ahead = (R.At.X - One.At.X) * (One.Along > 0.0 ? 1.0 : -1.0);
						if (R.Row != 0 || Ahead < -3.0 || Ahead > 12.0 || std::fabs(R.At.Z - One.At.Z) > 1.5) continue;
						const Vec To = Vec{ R.At.X, R.At.Y, R.At.Z + 1.5 } - Eye;
						++RailMen;
						RailClear += Hers.Hit(Eye, To.Unit(), To.Length()) >= To.Length() - 0.35 ? 1 : 0;
					}
				}
			}
		std::printf("  %-16s %2zu light guns, %2d with men by them, %2d filmed; rails %d of 4\n", Her.Name.c_str(), Her.Guns.size(), Here, Has, Sides);
	}
	std::printf("aboard: %d guns, %d manned, %d filmed (%.1f men in each), %d of them with two men in three or more, %d of %d faces clear in her finest form, %d of %d cameras within a foot of steel, %d of %d rails, %d of %d men at them clear; %.2f ms a gun, %.2f at most\n",
		Guns, Manned, Placed, Seen / std::max(Placed, 1), Third, Clear, Heads, Tight, Eyes, RailsPlaced, Rails, RailClear, RailMen, Ms / std::max(Manned, 1), Most);
	Is(Manned == 0 || Placed * 10 >= Manned * 6, "most manned guns can be filmed");
	Is(Clear == Heads, "the men it says it shows are seen");
	Is(Tight * 50 <= Eyes, "the camera stands in the open");
	Is(RailClear * 100 >= RailMen * 85, "the men at her rail are seen");
	std::printf("aboard: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
