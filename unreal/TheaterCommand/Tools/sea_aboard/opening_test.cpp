// The opening of a sea battle he commands, filmed aboard every finer ship (Battle/SeaOpening; Tools/sea_aboard/run.sh): her crew at
// ease, BEGIN pressed, the gong a second later. What the film shows is held to where her men really are by then and to her finest
// model, triangle by triangle: they are in the picture, nobody runs through the camera, it stands in the open, and it opens on time.
//
//   opening_test <Content/Models/Ships> NAME...
//   opening_test <Content/Models/Ships> say NAME...      every picture of them
#include "ships.h"

#include "Battle/SeaOpening.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

using FreeEye::Vec;
using AboardBench::Dot;
using SeaOpening::Part;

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

	/** One picture as it was filmed. */
	struct Filmed
	{
		Part What = Part::Ease;
		double From = 0.0, For = 0.0, Men = 0.0, Runs = 0.0, Backs = 0.0, Near = 1.0e9, Room = 1.0e9;
		int Moments = 0, Bare = 0, Still = 0, Dons = 0;
	};
}

int main(int Argc, char** Argv)
{
	if (Argc < 3) return 2;
	const std::string Ships = Argv[1];
	const bool bSay = std::string(Argv[2]) == "say";
	std::map<std::string, SeaAboard::Faces> Faces;
	std::map<std::string, SeaRush::Hers> Rush;
	std::string Wrong;
	Is(SeaAboard::ReadFaces(AboardBench::Text(Ships + "/../../Data/SeaAboard.json"), Faces, Wrong), "Content/Data/SeaAboard.json reads: " + Wrong);
	Is(SeaRush::Read(AboardBench::Text(Ships + "/../../Data/SeaRush.json"), Rush, Wrong), "Content/Data/SeaRush.json reads: " + Wrong);
	constexpr int Parts = static_cast<int>(Part::Count);
	int Battles = 0, Opened = 0, Whole = 0, Had[Parts] = {}, Moments[Parts] = {}, Bare[Parts] = {}, Dons = 0;
	double Men[Parts] = {}, Runs[Parts] = {}, WaitMost = 0.0, BeginMost = 0.0, FrameMost = 0.0, FrameSum = 0.0, Astray = 0.0, AstrayMost = 0.0;
	int Still = 0;     // (moments of the rush with nobody on the move,
	double Backs = 0.0; //  and how much of its picture the backs of men who stand take)
	long Frames = 0, Foreseen = 0, Off = 0;
	for (int I = bSay ? 3 : 2; I < Argc; ++I)
	{
		AboardBench::Hull Her;
		AboardBench::Steel Hers;
		std::string Why;
		if (!AboardBench::Read(Ships, Argv[I], Her, Why) || !Hers.Read(Ships, Her)
			|| !ShipCrew::ReadStations(AboardBench::Text(Ships + "/Stations/" + Argv[I] + ".json"), Her.Men.NearPoints, Her.Men.Posts.size(), Her.Men.Gong, Why))
		{
			Is(false, std::string(Argv[I]) + " does not read: " + Why);
			continue;
		}
		if (Her.Name.rfind("Submarine", 0) == 0)
		{
			Is(Rush.count(Her.Name) == 0, Her.Name + ": nobody runs on a submarine's deck, and there is no opening aboard her");
			continue;
		}
		const auto Known = Rush.find(Her.Name);
		Is(Known != Rush.end() && Known->second.NearPoints == Her.Men.NearPoints, Her.Name + ": the baked places are of this model (bake.sh makes them again)");
		if (Known == Rush.end()) continue;
		const std::shared_ptr<const ShipCrew::Plan> Plan = std::make_shared<const ShipCrew::Plan>(Her.Men);
		int Here = 0;
		constexpr int Times = 5;
		for (int Battle = 0; Battle < Times; ++Battle)
		{
			ShipCrew::Fleet Fleet;
			Fleet.bStations = true;
			Fleet.Lay(1, Plan, Fleet.KindOf("USA", Her.Men.bCarrier, false), 104729u * static_cast<uint32_t>(Battle + 1) + 11u);
			double Clock = 60.0;
			const auto Runs1 = [&Fleet, &Clock](double Till)
			{
				// (as the stage: her men take a step a frame while she is near the eye)
				Clock = Till;
				Fleet.Begin(Clock, ShipCrew::Eye());
				if (Fleet.Sees(1, { 0.0, 0.0, 5.0 })) Fleet.Lies(1, ShipCrew::Lying());
				ShipCrew::Picture None;
				Fleet.End(None);
			};
			SeaOpening::Film Film;
			SeaDirector::Aboard::Frame Lies; // (her own frame and the board are one here, and she lies at rest)
			Lies.Ahead = { 1.0, 0.0, 0.0 };
			Lies.Starboard = { 0.0, 1.0, 0.0 };
			Film.Of = [&](int Key, SeaAboard::Her& Out)
			{
				if (Key != 1) return false;
				Out.Decks = &Her.Decks;
				Out.Men = &Her.Men;
				Out.Guns = &Her.Guns;
				if (const auto At = Faces.find(Her.Name); At != Faces.end()) Out.Seen = &At->second;
				Out.Rush = &Known->second;
				Out.Foresee = [&Fleet](double Every, int Many, double GongIn, SeaRush::Crew& Then) { return Fleet.Foresee(1, Every, Many, GongIn, Then); };
				Out.Lies = Lies;
				return true;
			};
			Film.bSun = true;
			Film.SunFrom = 72.0 * Battle + 10.0;
			Film.SunUp = 28.0;
			const double Dt = Battle % 2 == 0 ? 1.0 / 60.0 : 1.0 / 31.0;
			const auto Now = []() { return std::chrono::steady_clock::now(); };
			const auto Ms = [](auto From) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count(); };
			// The card stands some seconds.
			while (Clock < 60.0 + 1.3 + 0.9 * Battle)
			{
				Runs1(Clock + Dt);
				const auto From = Now();
				Film.Waits(1, Dt);
				WaitMost = std::max(WaitMost, Ms(From));
			}
			++Battles;
			const auto Pressed = Now();
			const bool bOpens = Film.Begin(1);
			BeginMost = std::max(BeginMost, Ms(Pressed));
			if (!bOpens) continue;
			++Opened;
			++Here;
			const double Zero = Clock;
			bool bGong = false;
			std::vector<Filmed> All;
			SeaRush::Crew Then;
			double ThenAt = -1.0;
			double Next = 0.0;
			std::map<int, Vec> Stood; // (each man a quarter of a second before)
			SeaLiveEye::Shot Shot;
			for (;;)
			{
				Runs1(Clock + Dt);
				const double T = Clock - Zero;
				if (!bGong && T >= SeaOpening::GongAt)
				{
					ShipCrew::Happening Gong;
					Gong.What = ShipCrew::Happening::Is::Stations;
					Gong.At = Clock;
					Fleet.Tell(1, Gong);
					bGong = true;
				}
				// (what was foreseen two seconds after BEGIN, against what came)
				if (ThenAt < 0.0 && T >= 2.0)
				{
					ThenAt = Clock;
					Fleet.Foresee(1, 0.5, 14, -1.0, Then);
				}
				SeaRush::Crew Are;
				if (T >= Next || (ThenAt >= 0.0 && Clock - ThenAt < 7.0)) Fleet.Foresee(1, 0.5, 0, -1.0, Are);
				if (ThenAt >= 0.0)
				{
					const double K = (Clock - ThenAt) / 0.5;
					if (std::fabs(K - std::round(K)) * 0.5 < 0.5 * Dt && K > 0.5 && K < 14.5 && !Are.empty())
					{
						std::map<int, ShipCrew::Place> Told;
						for (const ShipCrew::Foreseen& Man : Then[static_cast<size_t>(std::lround(K))]) Told[Man.Whose] = Man.Feet;
						for (const ShipCrew::Foreseen& Man : Are[0])
							if (const auto At = Told.find(Man.Whose); At != Told.end())
							{
								const double Gap = std::sqrt(std::pow(At->second.X - Man.Feet.X, 2) + std::pow(At->second.Y - Man.Feet.Y, 2) + std::pow(At->second.Z - Man.Feet.Z, 2));
								++Foreseen;
								Astray += Gap;
								AstrayMost = std::max(AstrayMost, Gap);
								Off += Gap > 0.6 ? 1 : 0;
							}
					}
				}
				const auto From = Now();
				const bool bIs = Film.Frame(Dt, Shot);
				const double Took = Ms(From);
				FrameMost = std::max(FrameMost, Took);
				FrameSum += Took;
				++Frames;
				if (!bIs) break;
				if (Shot.bCut)
				{
					All.emplace_back();
					All.back().What = Film.Showing();
					All.back().From = T;
					Next = T;
				}
				if (All.empty()) break;
				Filmed& Is1 = All.back();
				Is1.For = T - Is1.From;
				if (T < Next) continue;
				Next = T + 0.25;
				if (Are.empty() && !Fleet.Foresee(1, 0.5, 0, -1.0, Are)) break;
				++Is1.Moments;
				Is1.Room = std::min(Is1.Room, Hers.Room(Shot.Eye));
				int Whom = 0, Move = 0;
				std::map<int, Vec> Stands;
				for (const ShipCrew::Foreseen& Man : Are[0]) Stands[Man.Whose] = Vec{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z };
				const Vec F = (Shot.Look - Shot.Eye).Unit(), R = Vec{ -F.Y, F.X, 0.0 }.Unit(), U{ F.Y * R.Z - F.Z * R.Y, F.Z * R.X - F.X * R.Z, F.X * R.Y - F.Y * R.X };
				const double Half = std::tan(0.5 * Shot.Lens * 3.14159265 / 180.0);
				for (const ShipCrew::Foreseen& Man : Are[0])
				{
					const Vec Feet{ Man.Feet.X, Man.Feet.Y, Man.Feet.Z }, Chest = Feet + Vec{ 0.0, 0.0, 0.7 * static_cast<double>(Man.High) };
					if (Feet.Z - Shot.Eye.Z < 0.5 && Feet.Z + Man.High - Shot.Eye.Z > -0.5) Is1.Near = std::min(Is1.Near, std::hypot(Feet.X - Shot.Eye.X, Feet.Y - Shot.Eye.Y));
					const Vec To = Chest - Shot.Eye;
					const double Deep = Dot(To, F), Long = To.Length();
					if (Deep < 0.8 || Long > 22.0 || std::fabs(Dot(To, R)) > Half * Deep || std::fabs(Dot(To, U)) > Half * Deep / 1.65) continue;
					// (behind a gun's shield his head is all there is to see of him, and enough)
					const Vec Head = Feet + Vec{ 0.0, 0.0, 0.94 * static_cast<double>(Man.High) } - Shot.Eye;
					if (Hers.Hit(Shot.Eye, To.Unit(), Long) < Long - 0.5 && (Is1.What != Part::Guns || Hers.Hit(Shot.Eye, Head.Unit(), Head.Length()) < Head.Length() - 0.5)) continue;
					++Whom;
					Is1.Runs += Man.bRuns || Man.bLadder ? 1.0 : 0.0;
					const auto Was = Stood.find(Man.Whose);
					const bool bMoves = (Man.bRuns || Man.bLadder) && (Was == Stood.end() || (Feet - Was->second).Length() > 0.12);
					Move += bMoves ? 1 : 0;
					if (!bMoves && Long < 6.0 && std::cos(Man.Facing) * To.X + std::sin(Man.Facing) * To.Y > 0.5 * std::hypot(To.X, To.Y)) Is1.Backs += 0.27 / (Half * Long);
					Is1.Dons += Is1.What == Part::Guns && Man.Gun == Film.AtGun() && Man.bRuns ? 1 : 0;
				}
				Is1.Men += Whom;
				Is1.Bare += Whom == 0 ? 1 : 0;
				Is1.Still += Move == 0 ? 1 : 0;
				Stood.swap(Stands);
			}
			const std::string Named = Her.Name + ", battle " + std::to_string(Battle);
			Is(!All.empty() && All[0].What == Part::Ease && All[0].From < 0.05, Named + ": it opens at BEGIN on her men at ease");
			Whole += All.size() == 3 ? 1 : 0;
			double Runs2 = 0.0;
			for (const Filmed& One : All)
			{
				const size_t K = static_cast<size_t>(One.What);
				++Had[K];
				Moments[K] += One.Moments;
				Bare[K] += One.Bare;
				Men[K] += One.Men;
				Runs[K] += One.Runs;
				Runs2 += One.Runs;
				if (One.What == Part::Guns) Dons += One.Dons > 0 ? 1 : 0;
				Is(One.Near > 0.55, Named + ": nobody runs through the camera (" + SeaOpening::NameOf(One.What) + ", " + std::to_string(One.Near) + " m)");
				// (the places at her guns are Battle/SeaAboard's, held to her steel by aboard_test.cpp)
				Is(One.Room > (One.What == Part::Guns ? 0.2 : 0.3), Named + ": the camera stands in the open (" + SeaOpening::NameOf(One.What) + ", " + std::to_string(One.Room) + " m)");
				Is(One.Bare * 3 <= One.Moments, Named + ": her men are in the picture (" + SeaOpening::NameOf(One.What) + ", none at " + std::to_string(One.Bare) + " of " + std::to_string(One.Moments) + ")");
				Is(std::fabs(One.For - SeaOpening::Stands[K]) < 0.1, Named + ": each picture stands its time (" + SeaOpening::NameOf(One.What) + ", " + std::to_string(One.For) + " s)");
				if (One.What == Part::Rush)
				{
					Still += One.Still;
					Backs += One.Backs;
					Is(One.Still * 2 <= One.Moments, Named + ": the rush is of men on the move (nobody moves at " + std::to_string(One.Still) + " of " + std::to_string(One.Moments) + ")");
					Is(One.Backs < 0.4 * One.Moments, Named + ": the rush is not seen over the backs of men who stand (" + std::to_string(One.Backs / std::max(One.Moments, 1)) + " of the picture)");
				}
				if (bSay) std::printf("%-16s %d %-17s from %5.2f for %4.2f s: %4.1f men, %4.1f of them run, none at %d of %d, nearest %4.2f, room %4.2f\n", Her.Name.c_str(), Battle, SeaOpening::NameOf(One.What), One.From, One.For,
					One.Men / std::max(One.Moments, 1), One.Runs / std::max(One.Moments, 1), One.Bare, One.Moments, One.Near, One.Room);
			}
			Is(Runs2 > 0.0, Named + ": somebody is seen to run");
		}
		std::printf("%-16s %d of %d battles opened, %zu places\n", Her.Name.c_str(), Here, Times, Known->second.Stands.size());
	}
	std::printf("%d of %d battles opened on the film, %d with all three pictures\n", Opened, Battles, Whole);
	for (int K = 0; K < Parts; ++K)
		std::printf("  %-17s %d times: %.1f men in the picture, %.1f of them on the run; nobody in %.1f %% of its moments\n", SeaOpening::NameOf(static_cast<Part>(K)), Had[K], Men[K] / std::max(Moments[K], 1), Runs[K] / std::max(Moments[K], 1),
			100.0 * Bare[K] / std::max(Moments[K], 1));
	std::printf("  of the rush, nobody on the move in %.1f %% of its moments, backs of men who stand across %.1f %% of the picture\n", 100.0 * Still / std::max(Moments[1], 1), 100.0 * Backs / std::max(Moments[1], 1));
	std::printf("  a man comes to the gun as it is filmed in %d of %d; what is foreseen up to 7 s ahead is %.2f m out (at most %.1f), more than 0.6 m for %.1f %% of the men\n", Dons, Had[2], Astray / static_cast<double>(std::max(Foreseen, 1L)), AstrayMost,
		100.0 * static_cast<double>(Off) / static_cast<double>(std::max(Foreseen, 1L)));
	std::printf("  ms: a frame of the card at most %.2f, BEGIN at most %.2f, a frame of the film %.3f, at most %.2f\n", WaitMost, BeginMost, FrameSum / static_cast<double>(std::max(Frames, 1L)), FrameMost);
	Is(Whole * 20 >= Opened * 19, "the film has its three pictures");
	Is(static_cast<double>(Off) < 0.05 * static_cast<double>(std::max(Foreseen, 1L)), "her men go where they were foreseen");
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
