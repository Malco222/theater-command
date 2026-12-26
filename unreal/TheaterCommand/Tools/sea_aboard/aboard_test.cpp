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
	int Guns = 0, Manned = 0, Placed = 0, Rails = 0, RailsPlaced = 0, Heads = 0, Clear = 0, Tight = 0, Eyes = 0, Third = 0, Few = 0, Shaded = 0;
	double Ms = 0.0, Most = 0.0, Seen = 0.0, RailMs = 0.0, RailMost = 0.0, RailMen = 0.0;
	int Turning = 0, TurnedTo = 0, TurnedEyes = 0, TurnedTight = 0, TurnedMen = 0, TurnedSeen = 0, TurnedBare = 0, Stood = 0, Unserved = 0, TurnedShaded = 0;
	int Posts = 0, Stands = 0, Turned = 0, Right = 0, RightLit = 0, Left = 0, LeftLit = 0;
	double Astray = 0.0;
	double TurnedMs = 0.0, Nearest = 180.0;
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
		// Her deck is where her men stand on it (bow for bow, and hand for hand), and a low sun on her right hand reaches the men there
		// and is kept from those on her left.
		const auto Under = [&Her](double X, double Y) { double Z = 0.0; return SeaAboard::DeckUnder(Her.Decks, X, Y, Z) ? Z : 0.0; };
		for (const ShipCrew::Post& Man : Her.Men.Posts)
		{
			if (Man.Group != 0 || Man.bOn) continue;
			++Posts;
			Stands += std::fabs(Under(Man.At.X, Man.At.Y) - Man.At.Z) < 0.6 ? 1 : 0;
			Turned += std::fabs(Under(-Man.At.X, -Man.At.Y) - Man.At.Z) < 0.6 ? 1 : 0;
			if (std::fabs(Man.At.Y) < 2.5) continue;
			const bool bLit = SeaSoak::SunAt(Vec{ Man.At.X, Man.At.Y, Man.At.Z + 1.2 }, Vec{ 0.1, 0.98, 0.16 }, Under) > 0.5;
			++(Man.At.Y > 0.0 ? Right : Left);
			(Man.At.Y > 0.0 ? RightLit : LeftLit) += bLit ? 1 : 0;
		}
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
			if (!bIs)
			{
				// (her upper works stand between them and the sun: with it on them there is a place)
				Shaded += SeaAboard::ByGun(Ship, Gun.N, Vec(), static_cast<unsigned>(Guns), One) ? 1 : 0;
				continue;
			}
			++Placed;
			// (a gun whose men are down, but for one of several, is not gone to)
			{
				SeaAboard::Men Scene;
				int At = static_cast<int>(Men.Heads.size());
				Scene.Of = [&](int, SeaAboard::Her& Out) { Out = Ship; Out.Serve = [&](int N) { return N == Gun.N ? At : 0; }; return true; };
				Aboard::Stand Then;
				bool bRight = Scene.ByGun(1, Gun.N, Vec{ 0.0, 0.94, 0.34 }, static_cast<unsigned>(Guns), Then) && Then.Men == One.Men;
				if (At > 1) At = 1, bRight = bRight && !Scene.ByGun(1, Gun.N, Vec{ 0.0, 0.94, 0.34 }, static_cast<unsigned>(Guns), Then);
				At = 0;
				Is(bRight && !Scene.ByGun(1, Gun.N, Vec{ 0.0, 0.94, 0.34 }, static_cast<unsigned>(Guns), Then), Her.Name + " gun " + std::to_string(Gun.N) + ": gone to only while its men are there");
			}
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
			Is(One.Lens >= 34.0 && One.Lens <= 54.0 && One.Eye0.Finite() && One.Look1.Finite(), Her.Name + " gun " + std::to_string(Gun.N) + ": a picture");
			const double Off = (One.Eye0 - One.Look0).Length();
			Is(Off > 4.0 && Off < 9.5, Her.Name + " gun " + std::to_string(Gun.N) + ": " + std::to_string(Off) + " m off");
		}
		// (her guns that turn, each half way between two of the turns it was tried at and on its way to the next, the steel of the
		// gun and its shield turned with it)
		Ship.Mounts = &Her.Mounts;
		for (size_t M = 0; M < Her.Mounts.Mounts.size(); ++M)
		{
			const ShipGunMounts::Mount& Of = Her.Mounts.Mounts[M];
			SeaAboard::Crew Men;
			if (!SeaAboard::CrewOf(Ship, Of.N, Men)) continue;
			for (int Turn = -165; Turn <= 165; Turn += 66)
			{
				const SeaAboard::Laid As{ static_cast<double>(Turn), 38.0 }, Then{ Turn + 14.0, 30.0 };
				if (!Of.bRound && (As.Turn < -Of.Port || Then.Turn > Of.Starboard)) continue;
				++Turning;
				// (her living crew about that gun, a second after it was laid so, against where the camera takes the men to be)
				ShipCrew::Crew Living;
				Living.Begin(Her.Men, 21u, 0.0);
				Living.Lay({ { Of.N, As.Turn, As.Raise } });
				for (int K = 1; K <= 10; ++K) Living.Step(0.1 * K, false, { 0.0, 0.0, 1.0 });
				const bool bServed = SeaAboard::CrewOf(Ship, Of.N, Men, As);
				Unserved += bServed ? 0 : 1;
				Is(bServed == (Living.At(Of.N) > 0), Her.Name + " gun " + std::to_string(Of.N) + " turned " + std::to_string(Turn) + ": served by nobody, or taken for that");
				size_t Which = 0;
				for (const ShipCrew::Man& Man : Living.Men())
				{
					if (!bServed || Man.Post < 0 || Her.Men.Posts[static_cast<size_t>(Man.Post)].Gun != Of.N || Her.Men.Posts[static_cast<size_t>(Man.Post)].Group != 0) continue;
					const Vec Head = Which < Men.Heads.size() ? Men.Heads[Which] : Vec{ 1e9, 1e9, 0.0 };
					++Which;
					Astray = std::max(Astray, std::hypot(Head.X - Man.At.X, Head.Y - Man.At.Y));
				}
				Stood += static_cast<int>(Which);
				Aboard::Stand One;
				const auto Began = std::chrono::steady_clock::now();
				const bool bIs = SeaAboard::ByGun(Ship, Of.N, Vec{ 0.0, 0.94, 0.34 }, static_cast<unsigned>(Turning), One, As, Then);
				TurnedMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
				if (!bIs)
				{
					TurnedShaded += SeaAboard::ByGun(Ship, Of.N, Vec(), static_cast<unsigned>(Turning), One, As, Then) ? 1 : 0;
					continue;
				}
				++TurnedTo;
				Hers.Skip = static_cast<int>(M);
				int Least = 99;
				for (const SeaAboard::Laid& Lies : { As, Then })
				{
					const AboardBench::Steel Posed = Hers.Turn(static_cast<int>(M), Of, Lies);
					Hers.Moved = &Posed;
					SeaAboard::CrewOf(Ship, Of.N, Men, Lies);
					for (const Vec& Eye : { One.Eye0, One.Eye1 })
					{
						++TurnedEyes;
						TurnedTight += Hers.Room(Eye) < 0.35 ? 1 : 0;
						Nearest = std::min(Nearest, SeaAboard::ClearOf(Men, Eye));
					}
					int There = 0;
					for (size_t K = 0; K < Men.Heads.size(); ++K) There += AboardBench::SeesFace(Hers, Men.Heads, K, One.Eye0) || AboardBench::SeesFace(Hers, Men.Heads, K, One.Eye1) ? 1 : 0;
					Least = std::min(Least, There);
				}
				Hers.Skip = -1;
				Hers.Moved = nullptr;
				TurnedMen += One.Men;
				TurnedSeen += std::min(Least, One.Men);
				TurnedBare += Least == 0 ? 1 : 0;
			}
		}
		Ship.Mounts = nullptr;
		// (her rails: afloat and leaning ten degrees away from the side her men go over)
		int Sides = 0;
		for (const int Side : { 1, -1 })
			for (const double List : { 2.0, 12.0 })
			for (const uint32_t Crew : { 99u, 4711u })
			{
				if (Her.Men.Rails[Side > 0 ? 1 : 0].size() < 6) continue;
				++Rails;
				const double A = -Side * List * 3.14159265 / 180.0; // (that side high)
				Ship.Lies.At = Vec{ 1000.0, 2000.0, -1.0 };
				Ship.Lies.Ahead = Vec{ 0.6, 0.8, 0.0 };
				Ship.Lies.Starboard = Vec{ 0.8 * std::cos(A), -0.6 * std::cos(A), -std::sin(A) };
				Ship.Lies.Up = Vec{ 0.8 * std::sin(A), -0.6 * std::sin(A), std::cos(A) };
				// (another crew than those the places were chosen by, as it stands there while some go over)
				const std::vector<std::vector<Vec>> Men{ AboardBench::Crowd(Her.Men, Side, Crew, -Side * A) };
				int Asked = 0;
				Ship.Rail = [&](int At, std::vector<double>& Along)
				{
					Along.clear();
					++Asked;
					for (const Vec& Man : Men[0])
						if (At == Side) Along.push_back(Man.X);
					return true;
				};
				Aboard::Rail One;
				const auto Began = std::chrono::steady_clock::now();
				const bool bIs = SeaAboard::ByRail(Ship, Side, Vec{ 0.0, 0.94, 0.34 }, 3u, One);
				const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
				RailMs += Took;
				RailMost = std::max(RailMost, Took);
				if (!bIs) continue;
				++RailsPlaced;
				++Sides;
				double Near = 0.0;
				for (const double U : { 0.0, 1.0 })
				{
					++Eyes;
					Tight += Hers.Room(SeaAboard::RailEye(Ship.Lies, One, U)) < 0.35 ? 1 : 0;
					Near += 0.5 * AboardBench::RailFrom(Hers, Men, Ship.Lies, One, U, 0.0).Near;
				}
				RailMen += Near;
				Few += Near < 3.0 ? 1 : 0;
				if (Near < 3.0) std::printf("    %s rail %+d, list %2.0f: at %.1f of %.0f m, only %.1f men seen from near\n", Her.Name.c_str(), Side, List, One.At.X, Her.Men.Long, Near);
				// (she burns there: another place, or none)
				Ship.Burns = { One.At.X + 0.5 * One.Along };
				Aboard::Rail Other;
				if (SeaAboard::ByRail(Ship, Side, Vec{ 0.0, 0.94, 0.34 }, 3u, Other)) Is(std::fabs(Other.At.X + 0.5 * Other.Along - Ship.Burns[0]) >= 10.0, Her.Name + ": not where she burns");
				Ship.Burns.clear();
				// (nobody at that rail: no picture of it; not known: as good a one as any)
				Ship.Rail = [](int, std::vector<double>& Along) { Along.clear(); return true; };
				Is(Asked > 0 && !SeaAboard::ByRail(Ship, Side, Vec{ 0.0, 0.94, 0.34 }, 3u, Other), Her.Name + ": an empty rail filmed");
				Ship.Rail = nullptr;
				Is(SeaAboard::ByRail(Ship, Side, Vec{ 0.0, 0.94, 0.34 }, 3u, Other), Her.Name + ": no rail without word of her men");
			}
		std::printf("  %-16s %2zu light guns, %2d with men by them, %2d filmed; rails %d of 8\n", Her.Name.c_str(), Her.Guns.size(), Here, Has, Sides);
	}
	std::printf("aboard: %d guns, %d manned, %d filmed (%.1f men in each), %d of them with two men in three or more, %d of %d faces clear in her finest form, %d of %d cameras within a foot of steel, %d of %d rails (%.1f men seen from near at each, fewer than three at %d); %.2f ms a gun, %.2f at most, %.2f a rail, %.2f at most\n",
		Guns, Manned, Placed, Seen / std::max(Placed, 1), Third, Clear, Heads, Tight, Eyes, RailsPlaced, Rails, RailMen / std::max(RailsPlaced, 1), Few, Ms / std::max(Manned, 1), Most, RailMs / std::max(Rails, 1), RailMost);
	std::printf("aboard: %d turned guns, %d filmed, %d of the %d faces said to be seen, nobody's at %d, %d of %d cameras within a foot of steel, the barrel at least %.0f degrees past them; %.2f ms each\n",
		Turning, TurnedTo, TurnedSeen, TurnedMen, TurnedBare, TurnedTight, TurnedEyes, Nearest, TurnedMs / std::max(Turning, 1));
	std::printf("aboard: %d manned guns and %d turned ones left alone because their men stand in her shade\n", Shaded, TurnedShaded);
	std::printf("aboard: %d men about turned guns, none more than %.2f m from where the camera takes him to be; %d guns their gunner cannot follow\n", Stood, Astray, Unserved);
	std::printf("aboard: %d of %d men stand on her deck as it is looked up (%d with bow for stern); a low sun to starboard reaches %d of %d men there and %d of %d to port\n", Stands, Posts, Turned, RightLit, Right, LeftLit, Left);
	// (what is known of her decks is the topmost: one man in five or so has a gallery or a turret's overhang above him)
	Is(Posts > 0 && Stands * 4 >= Posts * 3 && Turned * 2 < Stands, "her men stand on her deck as it is looked up");
	Is(RightLit * 10 >= Right * 8 && LeftLit * 10 <= Left * 6, "the sun reaches her men on its side, and few beyond");
	Is(Stood > 0 && Astray < 0.1, "the camera knows where the men about a turned gun stand");
	Is((TurnedTo + TurnedShaded) * 10 >= Turning * 8 && TurnedTo * 2 >= Turning, "most guns can be filmed however they are turned");
	Is(TurnedSeen * 10 >= TurnedMen * 8 && TurnedBare * 50 <= TurnedTo, "the men at a turned gun are seen");
	Is(TurnedTight * 50 <= TurnedEyes, "the camera beside a turned gun stands in the open");
	Is(TurnedTo == 0 || Nearest > 20.0, "no barrel points into the camera");
	Is(Manned == 0 || ((Placed + Shaded) * 10 >= Manned * 6 && Placed * 5 >= Manned * 2), "most manned guns can be filmed");
	Is(Clear == Heads, "the men it says it shows are seen");
	Is(Tight * 50 <= Eyes, "the camera stands in the open");
	Is(Few * 20 <= RailsPlaced, "her men are seen at her rail");
	Is(RailsPlaced * 10 >= Rails * 7, "most rails can be filmed");
	std::printf("aboard: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
