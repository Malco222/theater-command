// His camera alongside a ship (Battle/SeaDeckEye), without the engine: round every ship of the game that has a crew, in a
// player's hands who does everything at once, while she turns, rolls and lists. Holds that the eye is never in her steel nor
// under the water, that no frame jolts, that her men are in the picture where it begins, and that it goes near and lets go.
//
// Usage: deck_eye_test Content/Models/Ships/Fine [NAME ...]
#include "Battle/SeaDeckEye.h"
#include "Battle/ShipFineCore.h"

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

using SeaDeckEye::Lying;
using SeaDeckEye::Shape;
using SeaDeckEye::Vec;
using SeaDeckEye::View;

namespace
{
	constexpr double Rad = 3.14159265358979323846 / 180.0;
	int Wrong = 0, Asked = 0;
	std::map<std::string, int> Said;
	void Hold(bool bTrue, const std::string& Ship, const std::string& What)
	{
		++Asked;
		if (bTrue) return;
		++Wrong;
		if (Said[Ship + What.substr(0, 24)]++ < 2) std::printf("WRONG  %s: %s\n", Ship.c_str(), What.c_str());
	}
	std::string Words(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[256];
		std::snprintf(Line, sizeof Line, Form, A, B, C, D);
		return Line;
	}

	std::string Text(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
	}
	bool Mesh(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		const std::string Packed = Text(Path);
		uint32_t Long = 0;
		const size_t Head = Packed.empty() ? 0 : ShipFineCore::PackedHead(reinterpret_cast<const uint8_t*>(Packed.data()), Packed.size(), Long);
		if (Head == 0) return false;
		std::vector<uint8_t> Raw(Long);
		uLongf Got = Long;
		return uncompress(Raw.data(), &Got, reinterpret_cast<const uint8_t*>(Packed.data()) + Head, Packed.size() - Head) == Z_OK && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	/** How far the eye stands off her steel, straight out to her side: against her own grid, half metre by half metre, not
	 * the wall the view keeps to (less than 0: in her). */
	double OffSteel(const ShipDecks::Grid& G, const Vec& Eye)
	{
		const std::vector<float>& Hers = G.Side[Eye.Y >= 0.0 ? 1 : 0];
		const double Out = std::fabs(Eye.Y);
		const int CX = static_cast<int>(std::floor((-Eye.X - G.X0) / G.Cell)), CZ = static_cast<int>(std::floor((Eye.Z - G.Z0) / G.Cell));
		double Least = 1e9;
		for (int Z = std::max(0, CZ - 1); Z <= std::min(G.Tall - 1, CZ + 1); ++Z)
			for (int X = std::max(0, CX - 1); X <= std::min(G.Cols - 1, CX + 1); ++X)
				if (const float Has = Hers[static_cast<size_t>(Z) * static_cast<size_t>(G.Cols) + static_cast<size_t>(X)]; Has > 0.f) Least = std::min(Least, Out - static_cast<double>(Has));
		return Least;
	}

	/** Her men on that side within Far metres whom the picture (50 degrees across, 16 to 10) has whole; the tallest's share of its height. */
	int InPicture(const Shape& Her, int Hand, const Vec& Eye, const Vec& Look, double Far, double& OutTall)
	{
		const Vec F = (Look - Eye).Unit();
		const double Level = std::hypot(F.X, F.Y);
		const Vec R{ -F.Y / Level, F.X / Level, 0.0 }, U{ -F.X * F.Z / Level, -F.Y * F.Z / Level, Level };
		const double Wide = std::tan(25.0 * Rad), Tall = Wide / 1.6;
		int N = 0;
		OutTall = 0.0;
		for (const Vec& Man : Her.Men[Hand])
		{
			bool bIn = true;
			double Ahead = 0.0;
			for (const double Up : { 0.0, 1.75 })
			{
				const Vec D = Man + Vec{ 0.0, 0.0, Up } - Eye;
				Ahead = D.X * F.X + D.Y * F.Y + D.Z * F.Z;
				bIn = bIn && Ahead > 1.0 && std::fabs((D.X * R.X + D.Y * R.Y) / Ahead) < Wide && std::fabs((D.X * U.X + D.Y * U.Y + D.Z * U.Z) / Ahead) < Tall;
			}
			if (!bIn || Ahead > Far) continue;
			++N;
			OutTall = std::max(OutTall, 1.75 / Ahead / (2.0 * Tall));
		}
		return N;
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2) return 2;
	const std::string Folder = Argv[1];
	std::vector<std::string> Names(Argv + 2, Argv + Argc);
	if (Names.empty())
	{
		for (const auto& File : std::filesystem::directory_iterator(Folder))
			if (const std::string Name = File.path().filename().string(); Name.size() > 9 && Name.ends_with(".near.shp")) Names.push_back(Name.substr(0, Name.size() - 9));
		std::sort(Names.begin(), Names.end());
	}
	int Ships = 0;
	double Longest = 0.0;
	for (const std::string& Name : Names)
	{
		ShipFineCore::Mesh Model;
		ShipCrew::Plan Plan;
		std::string Error;
		// (her decks off her middle form, as the scene reads them)
		if (!Mesh(Folder + "/" + Name + ".mid.shp", Model)) { Hold(false, Name, "no model"); continue; }
		const ShipDecks::Grid Decks = ShipDecks::Of(Model.At.data(), Model.Points, Model.Index.data(), Model.Index.size());
		if (!ReadPlan(Text(Folder + "/../Crew/" + Name + ".json"), Decks, Plan, Error)) { Hold(false, Name, "no crew: " + Error); continue; }
		const auto Began = std::chrono::steady_clock::now();
		const Shape Her = SeaDeckEye::ShapeOf(Plan, Decks);
		const double Made = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		Longest = std::max(Longest, Made);
		Hold(Her.Good(), Name, "nobody to look at");
		if (!Her.Good()) continue;
		++Ships;

		std::mt19937 Dice(static_cast<unsigned>(std::hash<std::string>{}(Name)));
		auto Roll = [&Dice](double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); };
		double LeastOff = 1e9, LeastUp = 1e9, WorstKick = 0.0, MostTall = 0.0, LeastTall = 1e9, Pushed = 0.0;
		int Starts = 0, Peopled = 0, FewestMen = 1000;
		for (int Go = 0; Go < 24; ++Go)
		{
			// (from anywhere near her, looking anywhere)
			Lying Lies;
			Lies.At = Vec{ Roll(-9000.0, 9000.0), Roll(-9000.0, 9000.0), 0.0 };
			Lies.Heading = Roll(-3.0, 3.0);
			const double Way = Roll(-3.14, 3.14), Far = Roll(20.0, 160.0), X = Roll(-0.5, 0.5) * Plan.Long;
			const Vec Ahead{ std::sin(Lies.Heading), std::cos(Lies.Heading), 0.0 };
			const Vec Look = Lies.At + Ahead * X + Vec{ 0.0, 0.0, 10.0 };
			const Vec Eye = Look - Vec{ std::sin(Way) * Far, std::cos(Way) * Far, -Roll(4.0, 60.0) };
			View Is;
			Is.Begin(Her, Lies, Eye, Look, Way);
			const double Dt = 1.0 / 30.0, Rolls = Roll(0.0, 4.0) * Rad, List = Go % 4 == 3 ? Roll(-18.0, 18.0) * Rad : 0.0, Turning = Roll(-3.0, 3.0) * Rad;
			FreeEye::Input Feed;
			Feed.Aspect = 1.6;
			Vec WasHers, WasSpeed;
			double WasWay = 0.0, WasTurn = 0.0, T = 0.0, Next = 0.0;
			for (int F = 0; F < 1500; ++F, T += Dt)
			{
				Lies.Heading += Turning * Dt;
				Lies.At += Vec{ std::sin(Lies.Heading), std::cos(Lies.Heading), 0.0 } * (15.0 * Dt);
				const double Grown = std::min(1.0, T / 20.0);
				Lies.Heel = Rolls * std::sin(T * 0.8) * std::min(1.0, T) + List * Grown;
				Lies.Pitch = 0.3 * Rolls * std::sin(T * 1.1) * std::min(1.0, T);
				Lies.Heave = 0.7 * std::sin(T * 0.7) * std::min(1.0, T);
				Feed.Zoom = Feed.SlideRight = Feed.SlideAhead = 0.0;
				if (T > 2.0 && T >= Next)
				{
					Next = T + Roll(0.4, 3.0);
					auto Key = [&]() { return static_cast<double>(std::uniform_int_distribution<int>(-1, 1)(Dice)); };
					Feed.PanRight = Key();
					Feed.PanAhead = Key();
					Feed.Rise = Key();
					Feed.Turn = Key() * 90.0 * Dt;
					Feed.Tilt = Key() * 45.0 * Dt;
					Feed.Zoom = Roll(-1.2, 4.0);
					Feed.SlideRight = Roll(-0.4, 0.4);
					Feed.SlideAhead = Roll(-0.4, 0.4);
				}
				Is.Update(Her, Lies, Feed, Dt);
				// (in her own frame as she lies now, upright but for what the view took of her rocking: where her steel is)
				const Vec Hers = Is.Mine(Lies, Is.Eye()), At = Is.Mine(Lies, Is.Look());
				Hold(Is.Eye().Finite() && Is.Look().Finite(), Name, "a picture that is none");
				LeastOff = std::min(LeastOff, OffSteel(Decks, Hers));
				LeastUp = std::min(LeastUp, Is.Eye().Z);
				Hold(OffSteel(Decks, Hers) > 0.6, Name, Words("in her steel: %.1f %.1f %.1f, %.2f off", Hers.X, Hers.Y, Hers.Z, OffSteel(Decks, Hers)));
				const Vec Speed = (Hers - WasHers) * (1.0 / Dt), D = At - Hers;
				const double Heads = std::atan2(D.Y, D.X), Turn = std::remainder(Heads - WasWay, 6.283185307179586) / Dt;
				if (F > 1)
				{
					const double Kick = ((Speed - WasSpeed).Length() / std::max(Is.Arm(), 8.0) + std::fabs(Turn - WasTurn)) / Dt / Rad;
					if (F > 2) WorstKick = std::max(WorstKick, Kick);
				}
				Pushed = std::max(Pushed, std::fabs(D.Length() - Is.Arm()));
				WasHers = Hers; WasSpeed = Speed; WasWay = Heads; WasTurn = Turn;
				double Tall = 0.0;
				if (F == 45)
				{
					// (as it comes to rest, and once more as near as it goes)
					++Starts;
					const int Men = InPicture(Her, Is.Hand(), Hers, At, 40.0, Tall);
					FewestMen = std::min(FewestMen, Men);
					Peopled += Men >= 2 ? 1 : 0;
					LeastTall = std::min(LeastTall, Tall);
					FreeEye::Input Near = FreeEye::Input();
					Near.Aspect = 1.6;
					Near.Zoom = 20.0;
					View Close = Is;
					Close.Update(Her, Lies, Near, Dt);
					Near.Zoom = 0.0;
					for (int K = 0; K < 90; ++K) Close.Update(Her, Lies, Near, Dt);
					Hold(std::fabs(Close.Arm() - View::Nearest) < 0.05, Name, "the wheel does not bring it near");
					InPicture(Her, Close.Hand(), Close.Mine(Lies, Close.Eye()), Close.Mine(Lies, Close.Look()), 40.0, Tall);
					MostTall = std::max(MostTall, Tall);
					Near.Zoom = -10.0;
					Close.Update(Her, Lies, Near, Dt);
					Hold(Close.Left(), Name, "the wheel does not take it off again");
				}
			}
		}
		std::printf("  %-16s %3zu men; begins with %d or more in the picture (%d of %d with two), %.0f%% of it tall, near %.0f%%; off her steel %.1f m, over the water %.1f, pushed out %.1f; kick %.0f; made in %.1f ms\n", Name.c_str(),
			Her.Men[0].size() + Her.Men[1].size(), FewestMen, Peopled, Starts, 100.0 * LeastTall, 100.0 * MostTall, LeastOff, LeastUp, Pushed, WorstKick, Made);
		Hold(LeastUp > 2.0, Name, Words("the eye %.2f m over the water", LeastUp));
		Hold(WorstKick < 3500.0, Name, Words("a jolt of %.0f degrees a second squared", WorstKick));
		Hold(FewestMen >= 1, Name, "begins with none of her men in the picture");
	}
	std::printf("deck_eye_test: %d of %d held\n", Asked - Wrong, Asked);
	return Wrong == 0 && Ships > 0 ? 0 : 1;
}
