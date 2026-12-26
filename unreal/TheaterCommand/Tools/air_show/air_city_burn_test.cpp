// The city burning after a raid, and the last look back at it (AIR-SCENE.md item 145, release 2, 24 December 2026; Brian,
// that day: "realistic like I'm watching a World War II movie"; the Battle rules card's row "flyCityBurns").
//
// It plays each recorded raid as the scene does (AAirBattle::Tick: the clock at x1 with the slower pace, the show, the bomb
// run's eye, then this row's fires and its look back) and measures:
// - the fires (Battle/AirCityFire): only where a bomb struck houses or a wood, each after its bomb, apart from the others,
//   never more than the most, as many every time for as many bombs, the same again for the same battle;
// - their smoke (the effects kit's oil fire of the kind "city"): small at first, how high it stands as the raid leaves and
//   at the battle's end, and what it takes of the kit's room at the most;
// - the look back (Battle/AirLookBack): once, after the bomb run's own shots, its real seconds, the bomber and the fires in
//   the picture on every frame, no cloud between, no jump of the eye against her; none where nothing burns; given up at a
//   hand on the camera, and not begun while his hand was on it a moment ago;
// - the filmed fire (item 151, the row "flyGroundFire"): with it off the frame as before to the byte; with it on, flames and
//   smoke from the sea battles' sheet, seen from the bombers' height, on every frame of the look back, and room to spare;
// - fires that go from house to house (item 153, Battle/AirCityBlaze and the kit's BlockFire with its row "block"): over a made
//   town, roofs burn and no water does, quickly along a row and slowly over a street, more down the wind; two that meet are
//   one; the ground glows and is then black; each burning house has its own flames, lit as the fire reaches it, wide and with
//   no stalk of smoke; and over every raid, no texel of a river burnt, and room to spare;
// - the target seen close (item 154, Battle/AirCityHouses on the picture of the row "flySharpTown"): one house at a time glows,
//   bright and long in the great blocks, the streets dark between, no water ever, and is left as walls round black rooms; some
//   it passes by; a few great flames and many small, faint to an eye straight above; and over every raid the same;
// - a ship ablaze from end to end (item 152, the kit's ShipFire and its row "wall"): flames along her and nowhere off her,
//   one wall of smoke off all her length, small at first, and room to spare with every carrier of a fleet alight;
// - with --source <Source/TheaterCommand>: the row and the scene's hooks, read from its source (it cannot be built here).
//
// Usage: air_city_burn_test <towns.json> <battle-fx.json> <recording.json> ...
//        air_city_burn_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirCityBlaze.h"
#include "Battle/AirCityFire.h"
#include "Battle/AirCityHouses.h"
#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirLand.h"
#include "Battle/AirLookBack.h"
#include "Battle/AirShow.h"
#include "Battle/AirSky.h"
#include "Battle/LandJson.h"
#include "Effects/TheaterFxCore.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
	constexpr double Pi = 3.14159265358979323846;
	using Vec = AirShow::Vec;
	int Failed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s (%s)\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.c_str());
		Failed += bOk ? 0 : 1;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C, D);
		return Line;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	/** Where a point falls in a picture from Eye looking at Look through a lens Lens degrees across, 16 by 9: -1 to 1
	 * across and up inside it; false behind the eye. */
	bool InPicture(const Vec& Eye, const Vec& Look, double Lens, const Vec& P, double& OutX, double& OutY)
	{
		Vec F = Look - Eye;
		F = F * (1.0 / std::max(1e-6, std::sqrt(F.Dot(F))));
		Vec R(F.Y, -F.X, 0.0);
		R = R * (1.0 / std::max(1e-6, std::sqrt(R.Dot(R))));
		const Vec U(R.Y * F.Z - R.Z * F.Y, R.Z * F.X - R.X * F.Z, R.X * F.Y - R.Y * F.X);
		const Vec D = P - Eye;
		const double Z = D.Dot(F);
		if (Z <= 0.1) return false;
		const double Half = std::tan(Lens * 0.5 * Pi / 180.0);
		OutX = D.Dot(R) / (Z * Half);
		OutY = D.Dot(U) / (Z * Half * 9.0 / 16.0);
		return true;
	}

	/** The effects recipe, flattened. */
	class Recipe : public TheaterFx::Recipe
	{
	public:
		std::map<std::string, double> Numbers;
		std::map<std::string, std::string> Words;
		void Walk(const LandJson::Json& J, const std::string& Path)
		{
			using Type = LandJson::Json::Type;
			if (J.Kind == Type::Object)
			{
				for (size_t I = 0; I < J.Keys.size(); ++I) Walk(J.Values[I], Path.empty() ? J.Keys[I] : Path + "." + J.Keys[I]);
			}
			else if (J.Kind == Type::Array)
			{
				for (size_t I = 0; I < J.Items.size(); ++I) Walk(J.Items[I], Path + "." + std::to_string(I));
			}
			else if (J.Kind == Type::Number || J.Kind == Type::Bool) Numbers[Path] = J.Num();
			else if (J.Kind == Type::String) Words[Path] = J.Text;
		}
		bool Find(const char* Path, double& Out) const override
		{
			const auto At = Numbers.find(Path);
			if (At == Numbers.end()) return false;
			Out = At->second;
			return true;
		}
		bool FindWord(const char* Path, std::string& Out) const override
		{
			const auto At = Words.find(Path);
			if (At == Words.end()) return false;
			Out = At->second;
			return true;
		}
	};

	// ---- The choice of fires alone ----

	void Choice()
	{
		std::printf("which bombs light a fire\n");
		// (a raid of 36 bombers, twelve bombs each, sticks 13 m a bomb laid across four kilometres of streets)
		auto Raid = [](uint32_t Seed, const std::string& Ground, double Kg, int Bombers, AirCityFire::City& City) {
			City.Begin(Seed);
			std::vector<std::pair<double, Vec>> Hits;
			for (int B = 0; B < Bombers; ++B)
				for (int K = 0; K < 12; ++K)
				{
					const Vec At(((B * 7) % 36) * 110.0, ((B * 5) % 9) * 260.0 + K * 13.0, 0.0);
					const double Air = 800.0 + B * 0.4 + K * 0.11;
					Hits.push_back({ Air, At });
					City.Struck(Air, At.X, At.Y, Kg, Ground);
				}
			return Hits;
		};
		size_t Least = 1000, Most = 0;
		double Near = 1e9, Early = 1e9, Late = 0.0, Off = 0.0, Small = 1e9, Big = 0.0;
		const AirCityFire::Tune How;
		for (uint32_t Seed = 1; Seed <= 300; ++Seed)
		{
			AirCityFire::City City;
			const auto Hits = Raid(Seed * 977u, "town", 250.0, 12, City);
			Least = std::min(Least, City.Fires().size());
			Most = std::max(Most, City.Fires().size());
			for (size_t I = 0; I < City.Fires().size(); ++I)
			{
				const AirCityFire::Fire& F = City.Fires()[I];
				for (size_t J = 0; J < I; ++J) Near = std::min(Near, std::hypot(F.X - City.Fires()[J].X, F.Y - City.Fires()[J].Y));
				double Best = 1e9, When = 0.0;
				for (const auto& [Air, At] : Hits)
					if (std::hypot(At.X - F.X, At.Y - F.Y) < Best) { Best = std::hypot(At.X - F.X, At.Y - F.Y); When = Air; }
				Off = std::max(Off, Best);
				Early = std::min(Early, F.LitAt - When);
				Late = std::max(Late, F.LitAt - When);
				Small = std::min(Small, F.Across);
				Big = std::max(Big, F.Across);
				if (F.Number != static_cast<int>(I)) ++Failed;
			}
		}
		Check(Least >= 6 && Most <= static_cast<size_t>(How.Most) && Most - Least <= 8, "twelve bombers over houses light much the same number of fires every time", Said("%.0f to %.0f in 300 raids", static_cast<double>(Least), static_cast<double>(Most)));
		Check(Near >= How.Apart, "no two on top of each other", Said("nearest %.0f m", Near));
		Check(Off < 0.5 && Early >= How.AfterLeast - 1e-9 && Late <= How.AfterMost + 1e-9, "each where a bomb struck, a moment after it", Said("%.1f m off at the most, %.1f to %.1f s after", Off, Early, Late));
		Check(Small >= How.AcrossLeast && Big <= How.AcrossMost && Big > 1.8 * Small, "of many sizes", Said("%.0f to %.0f m", Small, Big));
		AirCityFire::City Wet, Field, Wood, Whole, Again, Light, Odd;
		Raid(5, "water", 250.0, 36, Wet);
		Raid(5, "earth", 250.0, 36, Field);
		Raid(5, "woods", 250.0, 36, Wood);
		Raid(5, "town", 500.0, 36, Whole);
		Raid(5, "town", 500.0, 36, Again);
		Raid(5, "town", 60.0, 12, Light);
		Check(Wet.Fires().empty() && Field.Fires().empty(), "none on the water or an open field", Said("%.0f and %.0f", static_cast<double>(Wet.Fires().size()), static_cast<double>(Field.Fires().size())));
		Check(Wood.Fires().size() >= 2, "a wood burns too", Said("%.0f fires", static_cast<double>(Wood.Fires().size())));
		Check(Whole.Fires().size() == static_cast<size_t>(How.Most), "never more than the most", Said("%.0f of %.0f", static_cast<double>(Whole.Fires().size()), How.Most));
		bool bSame = Whole.Fires().size() == Again.Fires().size();
		for (size_t I = 0; bSame && I < Whole.Fires().size(); ++I)
			bSame = Whole.Fires()[I].X == Again.Fires()[I].X && Whole.Fires()[I].LitAt == Again.Fires()[I].LitAt && Whole.Fires()[I].Across == Again.Fires()[I].Across;
		Check(bSame, "the same battle burns the same", "");
		Check(!Light.Fires().empty() && Light.Fires().size() < Whole.Fires().size(), "small bombs light fewer", Said("%.0f", static_cast<double>(Light.Fires().size())));
		Odd.Begin(3);
		for (int K = 0; K < 200; ++K)
		{
			Odd.Struck(std::nan(""), K * 200.0, 0.0, 250.0, "town");
			Odd.Struck(1.0, std::nan(""), 0.0, 250.0, "town");
			Odd.Struck(1.0, 0.0, INFINITY, 250.0, "town");
		}
		Check(Odd.Fires().empty(), "nothing lit at no place or no time", "");
	}

	// ---- The filmed fire (AIR-SCENE.md item 151, the row "flyGroundFire") ----

	/** What a kit's last frame showed: flames and pieces of smoke from the sheet, and pieces in all. */
	struct Showed
	{
		int Flames = 0, Smoke = 0, Pieces = 0;
		double Ink = 0.0; // (the filmed smoke's own colour, 0 to 255, the middle of it)
		std::vector<TheaterFx::Vec> Points;
		std::vector<uint8_t> Colours;
	};

	TheaterFx::Battle::View ViewFrom(const TheaterFx::Vec& Eye, const TheaterFx::Vec& To)
	{
		TheaterFx::Battle::View Look;
		Look.Eye = Eye;
		Look.Forward = (To - Eye).Unit();
		Look.Right = Look.Forward.Cross(TheaterFx::Vec(0.0, 0.0, 1.0)).Unit();
		Look.Up = Look.Right.Cross(Look.Forward).Unit();
		Look.HalfAcross = std::tan(20.0 * Pi / 180.0);
		Look.HalfUp = Look.HalfAcross * 9.0 / 16.0;
		Look.PixelsPerRadian = 1600.0 / (2.0 * Look.HalfAcross);
		return Look;
	}

	/** Lights Many oil fires of a kind, Across wide, 700 m apart, and draws them from Away off and as high for Seconds. */
	Showed Burned(const Recipe& Fx, bool bFilm, const char* Kind, double Across, int Many, double Away, double Seconds)
	{
		TheaterFx::Battle Kit;
		Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Kit.SetWind(TheaterFx::Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
		Kit.SetDrawBeyond(Kit.AirBeyond());
		if (bFilm) Kit.SetFilm(true, true);
		const TheaterFx::Battle::View Look = ViewFrom(TheaterFx::Vec(0.0, -Away, Away), TheaterFx::Vec(0.0, 0.0, 0.0));
		for (int K = 0; K < Many; ++K) Kit.OilFire(0.0, 900 + K, TheaterFx::Vec((K % 4 - 1.5) * 700.0, (K / 4 - 1.5) * 700.0, 0.0), Across, Kind);
		Showed Out;
		for (double T = 0.0; T <= Seconds + 1e-6; T += 0.1) Out.Pieces = std::max(Out.Pieces, Kit.Draw(T, Look));
		const std::vector<float>& Films = Kit.Films();
		const size_t Told = TheaterFx::Battle::FilmTold, Per = static_cast<size_t>(Kit.PerPuff());
		Out.Points = Kit.Points();
		Out.Colours = Kit.Colours();
		for (size_t I = 0; I * Told < Films.size(); ++I)
		{
			Out.Flames += Films[I * Told] == 1.0f ? 1 : 0;
			if (Films[I * Told] != 2.0f) continue;
			++Out.Smoke;
			Out.Ink += Out.Colours[I * Per * 4 + 1];
		}
		Out.Ink /= std::max(1, Out.Smoke);
		return Out;
	}

	void Filmed(const Recipe& Fx)
	{
		std::printf("the filmed fire\n");
		// (a recipe as it was before the film's own keys)
		Recipe Before = Fx;
		for (const char* Key : { "oil_fires.city.film_ink", "oil_fires.city.film_every_s", "oil_fires.ablaze.film_ink" }) Before.Numbers.erase(Key);
		Check(Before.Numbers.size() + 3 == Fx.Numbers.size(), "the recipe has the film's keys", "");
		for (const char* Kind : { "city", "ablaze" })
		{
			const Showed Now = Burned(Fx, false, Kind, 150.0, 2, 3000.0, 60.0), Was = Burned(Before, false, Kind, 150.0, 2, 3000.0, 60.0);
			bool bSame = Now.Points.size() == Was.Points.size() && Now.Colours == Was.Colours;
			for (size_t I = 0; bSame && I < Now.Points.size(); ++I) bSame = Now.Points[I].X == Was.Points[I].X && Now.Points[I].Y == Was.Points[I].Y && Now.Points[I].Z == Was.Points[I].Z;
			Check(bSame && Now.Flames + Now.Smoke == 0, std::string("without the film the keys change nothing, to the byte: ") + Kind, Said("%.0f pieces", Now.Pieces));
		}
		// (from 8.5 km off, past the 4 km the kit draws a fire's flames to by itself: the flames are the city's own reach)
		const Showed Far = Burned(Fx, true, "city", 150.0, 1, 6000.0, 60.0);
		Check(Far.Flames >= 5 && Far.Smoke >= 40, "a burning block's flames and smoke are the film's, seen from 8.5 km off", Said("%.0f flames, %.0f pieces of smoke", Far.Flames, Far.Smoke));
		const Showed Sparse = Burned(Before, true, "city", 150.0, 1, 6000.0, 60.0);
		Check(Far.Smoke > Sparse.Smoke * 3 / 2, "its smoke comes thick enough to stand as one column", Said("%.0f pieces for %.0f", Far.Smoke, Sparse.Smoke));
		Check(Far.Ink > Sparse.Ink * 1.02, "a little brighter than the sea's ink, or it is one flat black from above", Said("%.1f for %.1f", Far.Ink, Sparse.Ink));
		const Showed Black = Burned(Fx, true, "ablaze", 150.0, 1, 2000.0, 90.0), Pale = Burned(Before, true, "ablaze", 150.0, 1, 2000.0, 90.0);
		Check(Black.Ink < Pale.Ink * 0.95 && Black.Smoke == Pale.Smoke, "a burning carrier's column stays blacker up its length", Said("%.1f for %.1f", Black.Ink, Pale.Ink));
		// (the most fires a raid lights, all old enough that each has its whole column)
		const Showed Most = Burned(Fx, true, "city", AirCityFire::Tune().AcrossMost, AirCityFire::Tune().Most, 5000.0, 160.0);
		TheaterFx::Battle Kit;
		Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Check(Most.Pieces <= Kit.Room() * 9 / 10, "the most fires a raid can light, all at their full height, still leave the kit room", Said("%.0f pieces at the most of %.0f", Most.Pieces, Kit.Room()));
	}

	// ---- Fires that go from house to house (AIR-SCENE.md item 153) ----

	/** A town of rows: houses 16 m deep and 9 m high along east-west streets 16 m wide, a gap across them every 200 m, and a
	 * river a hundred metres wide along x = 400. */
	class Rows final : public AirLand::Country
	{
	public:
		static bool River(double X) { return X > 400.0 && X < 500.0; }
		static bool House(double X, double Y) { return !River(X) && Y - 32.0 * std::floor(Y / 32.0) < 16.0 && X - 200.0 * std::floor(X / 200.0) > 16.0; }
		void PaintSpan(const AirLand::Frame& F, int Row, int Col0, int Col1, uint8_t* Rgba, float* Heights) const override
		{
			const double Y = F.Y1() - (Row + 0.5) * F.Step;
			for (int Col = Col0; Col < Col1; ++Col)
			{
				const size_t I = static_cast<size_t>(Row) * static_cast<size_t>(F.W) + static_cast<size_t>(Col);
				const double X = F.X0 + (Col + 0.5) * F.Step;
				const uint8_t Water[4] = { 50, 62, 78, 255 }, Roof[4] = { 120, 78, 66, 255 }, Street[4] = { 104, 100, 92, 255 };
				std::copy_n(River(X) ? Water : House(X, Y) ? Roof : Street, 4, Rgba + I * 4);
				Heights[I] = House(X, Y) ? 9.0f : 0.0f;
			}
		}
		void ShadeRows(const AirLand::Frame&, int, int, uint8_t*, const float*) const override {}
		void GrassInk(uint8_t Rgb[3]) const override { std::fill_n(Rgb, 3, static_cast<uint8_t>(90)); }
	};

	void HouseToHouse(const Recipe& Fx)
	{
		std::printf("fires that go from house to house\n");
		using Blaze = AirCityFire::Blaze;
		AirLand::Frame Near;
		Near.X0 = Near.Y0 = -1024.0;
		Near.W = Near.H = 256;
		const Rows Town;
		std::vector<uint8_t> Clean(static_cast<size_t>(Near.W) * static_cast<size_t>(Near.H) * 4);
		std::vector<float> High(static_cast<size_t>(Near.W) * static_cast<size_t>(Near.H));
		for (int J = 0; J < Near.H; ++J) Town.PaintSpan(Near, J, 0, Near.W, Clean.data(), High.data());
		// (what of the ground a fire has changed by an air second: how many texels, how many of water, how far each way from a
		// place, how bright the houses are, and how many glow)
		struct Burnt
		{
			int Many = 0, Wet = 0, Glowing = 0;
			double West = 0.0, East = 0.0, North = 0.0, South = 0.0, Light = 0.0;
		};
		auto Seen = [&](Blaze& Fire, double From, double Air, double X, double Y, std::vector<uint8_t>* Kept = nullptr) {
			std::vector<uint8_t> Now = Clean;
			int Box[4] = { 0, 0, -1, -1 };
			for (double T = From; T <= Air + 1e-9; T += 0.5)
				for (size_t Which = 0; Which < Fire.Count(); ++Which) Fire.Paint(Which, T, Now.data(), false, Box);
			Burnt Out;
			int Houses = 0;
			for (int J = 0; J < Near.H; ++J)
				for (int K = 0; K < Near.W; ++K)
				{
					const size_t I = (static_cast<size_t>(J) * static_cast<size_t>(Near.W) + static_cast<size_t>(K)) * 4;
					if (std::equal(&Now[I], &Now[I] + 4, &Clean[I])) continue;
					const double AtX = Near.X0 + (K + 0.5) * Near.Step, AtY = Near.Y1() - (J + 0.5) * Near.Step;
					++Out.Many;
					Out.Wet += Rows::River(AtX) ? 1 : 0;
					Out.West = std::max(Out.West, X - AtX);
					Out.East = std::max(Out.East, AtX - X);
					Out.South = std::max(Out.South, Y - AtY);
					Out.North = std::max(Out.North, AtY - Y);
					Out.Glowing += Now[I] > Now[I + 2] + 50 ? 1 : 0;
					if (!Rows::House(AtX, AtY)) continue;
					++Houses;
					Out.Light += (Now[I] + Now[I + 1] + Now[I + 2]) / 3.0;
				}
			Out.Light /= std::max(1, Houses);
			if (Kept) *Kept = Now;
			return Out;
		};
		const double Wide = 200.0, Texels = 0.25 * Pi * Wide * Wide / 64.0;
		Blaze Still, Blown, Bank, Same, Early, Late;
		Still.Begin(Near, 0.0, 0.0, 11u);
		const std::vector<Blaze::Seat> Seats = Still.Catch(Town, 100.0, 0.0, 0.0, Wide);
		std::vector<uint8_t> Once, Twice;
		const Burnt All = Seen(Still, 100.0, 160.0, 0.0, 0.0, &Once);
		Check(std::fabs(All.Many - Texels) <= 2.0, "it burns as much ground as the fire is wide", Said("%.0f texels for %.0f", All.Many, Texels));
		Check(All.West + All.East > 1.2 * (All.North + All.South), "farther along a row than over the streets", Said("%.0f m by %.0f m", All.West + All.East, All.North + All.South));
		Early.Begin(Near, 0.0, 0.0, 11u);
		Early.Catch(Town, 100.0, 0.0, 0.0, Wide);
		const Burnt Young = Seen(Early, 100.0, 103.0, 0.0, 0.0), Older = Seen(Early, 103.5, 112.0, 0.0, 0.0);
		Check(Young.Many > All.Many / 12 && Young.Many < All.Many / 3 && Older.Many > Young.Many * 3 / 2 && Older.Many < All.Many * 3 / 4, "a good part of it burns at once, and it spreads as the eye watches", Said("%.0f texels after 3 s, %.0f after 12, %.0f after a minute", Young.Many, Older.Many, All.Many));
		Late.Begin(Near, 0.0, 0.0, 11u);
		Late.Catch(Town, 100.0, 0.0, 0.0, Wide);
		const Burnt Out = Seen(Late, 100.0, 330.0, 0.0, 0.0);
		Check(Older.Glowing > Older.Many / 6 && All.Glowing > 0 && Out.Glowing == 0 && Out.Light < 50.0, "its houses glow and then stand black", Said("%.0f of %.0f texels glow after 12 s, %.0f at the end, a gutted house at %.0f of 255", Older.Glowing, Older.Many, Out.Glowing, Out.Light));
		Same.Begin(Near, 0.0, 0.0, 11u);
		Same.Catch(Town, 100.0, 0.0, 0.0, Wide);
		Seen(Same, 100.0, 160.0, 0.0, 0.0, &Twice);
		Check(Once == Twice, "the same fire burns the same", "");
		Blown.Begin(Near, 8.0, 0.0, 11u);
		Blown.Catch(Town, 100.0, 0.0, 0.0, Wide);
		const Burnt Leant = Seen(Blown, 100.0, 160.0, 0.0, 0.0);
		Check(Leant.East > 1.25 * Leant.West, "farther down the wind than up it", Said("%.0f m and %.0f m", Leant.East, Leant.West));
		Bank.Begin(Near, 8.0, 0.0, 11u);
		Bank.Catch(Town, 100.0, 370.0, 0.0, 260.0);
		const Burnt Banked = Seen(Bank, 100.0, 160.0, 370.0, 0.0);
		Check(Banked.Many > 500 && Banked.Wet == 0 && Banked.East < 32.0, "no water burns, and it does not cross a river", Said("%.0f texels, %.0f of water, %.0f m toward the river 30 m off", Banked.Many, Banked.Wet, Banked.East));
		// (its houses: on roofs that burn, in the order they catch, over all of it)
		bool bOrder = true, bRoofs = true;
		double West = 0.0, East = 0.0;
		for (size_t I = 0; I < Seats.size(); ++I)
		{
			const Blaze::Seat& Seat = Seats[I];
			bOrder = bOrder && Seat.After >= (I ? Seats[I - 1].After : 0.0) && Seat.After <= AirCityFire::BlazeTune().Spread + 1e-6 && Seat.Size > 0.3 && Seat.Size < 2.5;
			bRoofs = bRoofs && Rows::House(Seat.X, Seat.Y);
			West = std::max(West, -Seat.X);
			East = std::max(East, Seat.X);
		}
		Check(Seats.size() >= 12 && static_cast<int>(Seats.size()) <= AirCityFire::BlazeTune().SeatsMost && bOrder && bRoofs && West > 0.6 * All.West && East > 0.6 * All.East, "flames of their own for houses all over it, in the order they catch", Said("%.0f houses, from %.0f m west to %.0f m east", static_cast<double>(Seats.size()), West, East));
		// (a second fire in the first one's midst, and one beside it)
		Blaze Two;
		Two.Begin(Near, 0.0, 0.0, 11u);
		Two.Catch(Town, 100.0, 0.0, 0.0, Wide);
		const std::vector<Blaze::Seat> Beside = Two.Catch(Town, 100.0, 120.0, 0.0, Wide);
		const Burnt Both = Seen(Two, 100.0, 160.0, 0.0, 0.0);
		Check(!Beside.empty() && Two.Count() == 2 && std::fabs(Both.Many - 2.0 * Texels) < 6.0, "two that meet are one wider fire, and no house burns twice", Said("%.0f texels for %.0f and %.0f", Both.Many, Texels, Texels));
		Blaze Odd;
		std::vector<uint8_t> Kept = Clean;
		int Box[4] = { 0, 0, 0, 0 };
		const bool bNothing = Odd.Catch(Town, 1.0, 0.0, 0.0, Wide).empty() && !Odd.Paint(0, 1.0, Kept.data(), false, Box);
		Odd.Begin(Near, std::nan(""), 0.0, 1u);
		Check(bNothing && Odd.Catch(Town, 1.0, 9000.0, 0.0, Wide).empty() && Odd.Catch(Town, std::nan(""), 0.0, 0.0, Wide).empty() && Odd.Catch(Town, 1.0, std::nan(""), 0.0, Wide).empty()
			&& Odd.Catch(Town, 1.0, 450.0, 0.0, 40.0).empty() && Odd.Count() == 0 && !Odd.Paint(3, 5.0, Kept.data(), false, Box) && Kept == Clean, "nothing burns off the picture, on the water, or at no place or time", "");

		// (and the kit's flames on them)
		std::vector<TheaterFx::Battle::FireSeat> Lit;
		for (const Blaze::Seat& Seat : Seats) Lit.push_back({ TheaterFx::Vec(Seat.X, Seat.Y, 0.0), Seat.Size, Seat.After });
		struct Drawn
		{
			int Flames = 0, Smoke = 0, Pieces = 0;
			double Off = 0.0, Stalk = 0.0, Wide = 0.0, Shine = 0.0;
			std::vector<TheaterFx::Vec> Points;
			std::vector<uint8_t> Colours;
		};
		auto Burn = [&](bool bFilm, bool bBlock, double Seconds, int Many) {
			TheaterFx::Battle Kit;
			Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
			Kit.SetWind(TheaterFx::Vec(0.0, 0.0, 0.0));
			Kit.SetDrawBeyond(Kit.AirBeyond());
			if (bFilm) Kit.SetFilm(true, true);
			const TheaterFx::Battle::View Look = ViewFrom(TheaterFx::Vec(0.0, -4000.0, 4000.0), TheaterFx::Vec(0.0, 0.0, 0.0));
			for (int K = 0; K < Many; ++K)
			{
				std::vector<TheaterFx::Battle::FireSeat> Moved = Lit;
				const TheaterFx::Vec By((K % 4) * 300.0, (K / 4) * 300.0, 0.0);
				for (TheaterFx::Battle::FireSeat& Each : Moved) Each.At = Each.At + By;
				if (bBlock) Kit.BlockFire(0.0, 900 + K, By, Many > 1 ? AirCityFire::Tune::Blocks().AcrossMost : Wide, "block", Moved);
				else Kit.OilFire(0.0, 900 + K, By, Wide, "block");
			}
			Drawn One;
			for (double T = 0.0; T <= Seconds + 1e-6; T += 0.1) One.Pieces = std::max(One.Pieces, Kit.Draw(T, Look));
			One.Points = Kit.Points();
			One.Colours = Kit.Colours();
			const std::vector<float>& Films = Kit.Films();
			const size_t Told = TheaterFx::Battle::FilmTold, Per = static_cast<size_t>(Kit.PerPuff());
			for (size_t I = 0; I * Told < Films.size(); ++I)
			{
				One.Smoke += Films[I * Told] == 2.0f ? 1 : 0;
				// (the light on the dust: neither flame nor smoke, and orange)
				const uint8_t* Colour = &One.Colours[I * Per * 4];
				double Strongest = 0.0;
				for (size_t J = 0; J < Per; ++J) Strongest = std::max(Strongest, static_cast<double>(Colour[J * 4 + 3]));
				One.Shine += Films[I * Told] == 0.0f && std::max(Colour[0], Colour[2]) > 2 * std::min(Colour[0], Colour[2]) ? Strongest : 0.0;
				if (Films[I * Told] != 1.0f) continue;
				++One.Flames;
				double Low = 1e9, High_ = -1e9, X0 = 1e9, X1 = -1e9, Y0 = 0.0;
				for (size_t J = 0; J < Per; ++J)
				{
					const TheaterFx::Vec& P = One.Points[I * Per + J];
					if (P.Z < Low) Y0 = P.Y;
					Low = std::min(Low, P.Z);
					High_ = std::max(High_, P.Z);
					X0 = std::min(X0, P.X);
					X1 = std::max(X1, P.X);
				}
				One.Wide = std::max(One.Wide, X1 - X0);
				for (size_t J = 0; J < Per; ++J)
					if (One.Points[I * Per + J].Z > Low + 0.7 * (High_ - Low)) One.Stalk = std::max(One.Stalk, static_cast<double>(One.Colours[(I * Per + J) * 4 + 3]));
				double Best = 1e9;
				for (const TheaterFx::Battle::FireSeat& Each : Lit) Best = std::min(Best, std::hypot(Each.At.X - 0.5 * (X0 + X1), Each.At.Y - Y0));
				One.Off = std::max(One.Off, Best);
			}
			return One;
		};
		const Drawn Now = Burn(true, true, 60.0, 1), Start = Burn(true, true, 3.0, 1);
		Check(Now.Flames >= static_cast<int>(Seats.size()) && Now.Off < 40.0 && Now.Smoke >= 40, "flames stand on every burning house, and their smoke is over them", Said("%.0f flames for %.0f houses, %.0f m off one at the most, %.0f pieces of smoke", Now.Flames, static_cast<double>(Seats.size()), Now.Off, Now.Smoke));
		Check(Start.Flames > 0 && Start.Flames * 3 < Now.Flames, "each lit as the fire reaches it", Said("%.0f flames after 3 s, %.0f after a minute", Start.Flames, Now.Flames));
		Check(Now.Stalk <= 0.0 && Now.Wide > 40.0, "wide, and no stalk of smoke of its own over any", Said("%.0f of 255 up there, the widest %.0f m", Now.Stalk, Now.Wide));
		const Drawn Bright = Burn(true, true, 6.0, 1), Dim = Burn(true, true, 45.0, 1);
		Check(Bright.Shine / Bright.Flames > 2.0 * Dim.Shine / Dim.Flames && Dim.Shine > 0.0, "its first half minute lights the bombs' dust the more", Said("%.0f of light a flame after 6 s, %.0f after 45", Bright.Shine / Bright.Flames, Dim.Shine / Dim.Flames));
		const Drawn Plain = Burn(false, true, 40.0, 1), Round = Burn(false, false, 40.0, 1);
		bool bSame = Plain.Points.size() == Round.Points.size() && Plain.Colours == Round.Colours && Plain.Flames + Plain.Smoke == 0;
		for (size_t I = 0; bSame && I < Plain.Points.size(); ++I) bSame = Plain.Points[I].X == Round.Points[I].X && Plain.Points[I].Y == Round.Points[I].Y && Plain.Points[I].Z == Round.Points[I].Z;
		Check(bSame, "without the filmed fire it is the kit's round one, to the byte", Said("%.0f pieces", Plain.Pieces));
		TheaterFx::Battle Kit;
		Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		const Drawn Most = Burn(true, true, 160.0, AirCityFire::Tune::Blocks().Most);
		Check(Most.Pieces <= Kit.Room() * 9 / 10, "the most of them a raid can light, all at their full height, still leave the kit room", Said("%.0f pieces at the most of %.0f, %.0f for one", Most.Pieces, Kit.Room(), Now.Pieces));
		// (a raid whose bombs' own dust would fill the room by itself: the fires keep every flame, the farthest dust goes)
		TheaterFx::Battle Full;
		Full.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Full.SetWind(TheaterFx::Vec(0.0, 0.0, 0.0));
		Full.SetDrawBeyond(Full.AirBeyond());
		Full.SetFilm(true, true);
		const TheaterFx::Battle::View Over = ViewFrom(TheaterFx::Vec(0.0, -4000.0, 4000.0), TheaterFx::Vec(0.0, 0.0, 0.0));
		Full.BlockFire(0.0, 900, TheaterFx::Vec(), Wide, "block", Lit);
		int Asked = 0, Flames = 0;
		for (double T = 0.0; T <= 60.0 + 1e-6; T += 0.1)
		{
			for (; Asked < 900 && T >= 40.0 + Asked * 0.01; ++Asked)
			{
				const TheaterFx::Vec Spot((Asked * 37 % 100 - 50) * 16.0, (Asked * 61 % 100) * 16.0, 0.0);
				Full.BombStick(T, 5000 + Asked, Spot, Spot, 1, "bomb_250kg", "town");
			}
			Full.Draw(T, Over);
		}
		for (size_t I = 0; I < Full.Films().size(); I += TheaterFx::Battle::FilmTold) Flames += Full.Films()[I] == 1.0f ? 1 : 0;
		Check(Full.Draw(60.1, Over) >= Full.Room() * 95 / 100 && Flames == Now.Flames, "with the kit's room full of bombs' dust the fires keep every flame", Said("%.0f flames for %.0f", Flames, Now.Flames));
	}

	// ---- The target seen close: one house at a time (AIR-SCENE.md item 154) ----

	/** A country's picture as the scene keeps the target's (AirBattleTown.cpp): its texels, and how high each stands. */
	struct Close
	{
		AirLand::Frame Frame;
		std::vector<uint8_t> Clean, Now, High;

		void Paint(const AirLand::Country& Country, const AirLand::Frame& F, bool bShade)
		{
			Frame = F;
			const size_t Many = static_cast<size_t>(F.W) * static_cast<size_t>(F.H);
			Clean.assign(Many * 4, 0);
			High.assign(Many, 0);
			std::vector<float> Heights(Many);
			auto Each = [&F](auto&& Rows_) {
				std::vector<std::thread> Threads;
				for (int K = 0; K < 4; ++K) Threads.emplace_back([&Rows_, &F, K]() { Rows_(F.H * K / 4, F.H * (K + 1) / 4); });
				for (std::thread& One : Threads) One.join();
			};
			Each([&](int Row0, int Row1) { for (int J = Row0; J < Row1; ++J) Country.PaintSpan(F, J, 0, F.W, Clean.data(), Heights.data()); });
			if (bShade) Each([&](int Row0, int Row1) { Country.ShadeRows(F, Row0, Row1, Clean.data(), Heights.data()); });
			for (size_t I = 0; I < Many; ++I)
			{
				Clean[I * 4 + 3] = 255;
				High[I] = static_cast<uint8_t>(std::clamp(Heights[I], 0.0f, 255.0f));
			}
			Now = Clean;
		}
		AirCityFire::Houses::Picture Picture() { return { Frame, Now.data(), High.data(), false }; }
	};

	void HouseByHouse(const Recipe& Fx)
	{
		std::printf("the target seen close: one house at a time\n");
		using AirCityFire::Houses;
		AirLand::Frame F;
		F.X0 = F.Y0 = -512.0;
		F.W = F.H = 512;
		F.Step = 2.0;
		const Rows Town;
		Close Sheet;
		Sheet.Paint(Town, F, false);
		// (what a fire has made of it by some second: the texels changed, by what stood there, and how they look)
		struct Told
		{
			int Many = 0, Wet = 0, Stray = 0, Houses = 0, Streets = 0, Passed = 0, Dark = 0, Walls = 0, Bright = 0;
			double Glow = 0.0, StreetGlow = 0.0, Far = 0.0;
		};
		auto Tell = [&](double X, double Y) {
			Told Out;
			for (int J = 0; J < F.H; ++J)
				for (int K = 0; K < F.W; ++K)
				{
					const size_t I = (static_cast<size_t>(J) * static_cast<size_t>(F.W) + static_cast<size_t>(K)) * 4;
					const double AtX = F.X0 + (K + 0.5) * F.Step, AtY = F.Y1() - (J + 0.5) * F.Step, Off = std::hypot(AtX - X, AtY - Y);
					const bool bHouse = Rows::House(AtX, AtY);
					if (std::equal(&Sheet.Now[I], &Sheet.Now[I] + 4, &Sheet.Clean[I]))
					{
						Out.Passed += bHouse && Off < 45.0 ? 1 : 0;
						continue;
					}
					++Out.Many;
					Out.Far = std::max(Out.Far, Off);
					Out.Wet += Rows::River(AtX) ? 1 : 0;
					const double Glow = 1.0 - Sheet.Now[I + 3] / 255.0, Light = (Sheet.Now[I] + Sheet.Now[I + 1] + Sheet.Now[I + 2]) / 3.0;
					(bHouse ? Out.Houses : Out.Streets) += 1;
					(bHouse ? Out.Glow : Out.StreetGlow) += Glow;
					Out.Bright += bHouse && Glow > 0.5 ? 1 : 0;
					Out.Dark += bHouse && Light < 45.0 ? 1 : 0;
					Out.Walls += bHouse && Light > 70.0 ? 1 : 0;
				}
			Out.Glow /= std::max(1, Out.Houses);
			Out.StreetGlow /= std::max(1, Out.Streets);
			return Out;
		};
		auto Burn = [&](Houses& Fire, double From, double Till) {
			int Box[4] = { 0, 0, -1, -1 };
			bool bBoxed = true;
			for (double T = From; T <= Till + 1e-9; T += 0.5)
				for (size_t Which = 0; Which < Fire.Count(); ++Which)
				{
					const std::vector<uint8_t> Before = T < From + 4.0 ? Sheet.Now : std::vector<uint8_t>();
					const bool bAny = Fire.Paint(Sheet.Picture(), Which, T, Box);
					for (size_t I = 0; I < Before.size(); ++I)
					{
						const int K = static_cast<int>(I / 4 % static_cast<size_t>(F.W)), J = static_cast<int>(I / 4 / static_cast<size_t>(F.W));
						bBoxed = bBoxed && (Before[I] == Sheet.Now[I] || (bAny && K >= Box[0] && K <= Box[2] && J >= Box[1] && J <= Box[3]));
					}
				}
			return bBoxed;
		};
		const double Wide = 160.0;
		Houses One, Same, Bank, Never;
		One.Begin(8.0, 0.0, 0.6, -0.8, 5u);
		const std::vector<AirCityFire::Blaze::Seat> Seats = One.Catch(Sheet.Picture(), 100.0, 0.0, 0.0, Wide);
		const bool bBoxed = Burn(One, 100.0, 103.0);
		const Told Young = Tell(0.0, 0.0);
		Burn(One, 103.5, 130.0);
		const Told Full = Tell(0.0, 0.0);
		const std::vector<uint8_t> Once = Sheet.Now;
		Check(bBoxed && Young.Many > 50 && Full.Many > 2 * Young.Many, "the fire is in the first houses within three seconds, and in their whole quarter within half a minute; its box holds every point it changes", Said("%.0f texels, then %.0f", Young.Many, Full.Many));
		Check(Full.Bright > 50 && Full.Glow > 0.1 && Full.StreetGlow < 0.25 * Full.Glow, "the houses glow, and the streets are dark between them", Said("%.2f of their light, the streets %.3f, %.0f texels bright", Full.Glow, Full.StreetGlow, Full.Bright));
		Burn(One, 130.5, 480.0);
		const Told Out = Tell(0.0, 0.0);
		Check(Out.Bright == 0 && Out.Glow <= 0.0 && Out.StreetGlow <= 0.0, "it burns out, to the last ember", Said("%.4f and %.4f of light left", Out.Glow, Out.StreetGlow));
		Check(Out.Dark * 10 > Out.Houses * 4 && Out.Walls * 20 > Out.Houses, "and leaves walls standing round black rooms", Said("of %.0f texels of house %.0f are black and %.0f a wall in the light", Out.Houses, Out.Dark, Out.Walls));
		const double Stood = 100.0 * Out.Passed / std::max(1, Out.Passed + Out.Houses);
		Check(Out.Passed > 0 && Stood < 25.0, "some houses it passed by", Said("%.1f in a hundred", Stood));
		Sheet.Now = Sheet.Clean;
		Same.Begin(8.0, 0.0, 0.6, -0.8, 5u);
		Same.Catch(Sheet.Picture(), 100.0, 0.0, 0.0, Wide);
		Burn(Same, 100.0, 130.0);
		Check(Once == Sheet.Now, "the same fire burns the same", "");
		// (no even stripes across the glow: every third texel no darker than the rest; "-TheaterAirOldBlocks" has them, and
		// from the bombers they read as rows of orange brick)
		auto Striped = [&](const std::vector<uint8_t>& Seen) {
			double Sum[2] = { 0.0, 0.0 }, Many[2] = { 0.0, 0.0 };
			for (size_t At = 0; At * 4 < Seen.size(); ++At)
			{
				const double Glow = 1.0 - Seen[At * 4 + 3] / 255.0;
				if (Glow <= 0.0) continue;
				const size_t Of = (At + (At >> 9)) % 3u == 0u ? 0 : 1;
				Sum[Of] += Glow;
				Many[Of] += 1.0;
			}
			return (Sum[0] / std::max(1.0, Many[0])) / std::max(1e-9, Sum[1] / std::max(1.0, Many[1]));
		};
		Houses Beamed;
		Sheet.Now = Sheet.Clean;
		Beamed.Begin(8.0, 0.0, 0.6, -0.8, 5u, AirCityFire::HouseTune::Before());
		const size_t SeatsWere = Beamed.Catch(Sheet.Picture(), 100.0, 0.0, 0.0, Wide).size();
		Burn(Beamed, 100.0, 130.0);
		const double Rows_ = Striped(Once), RowsWere = Striped(Sheet.Now);
		Check(std::abs(Rows_ - 1.0) < 0.12 && RowsWere < 0.8, "the glow has no rows in it", Said("every third texel %.2f of the rest, %.2f as before", Rows_, RowsWere));
		Check(Seats.size() > SeatsWere, "more flames stand over it than before", Said("%.0f, %.0f before", static_cast<double>(Seats.size()), static_cast<double>(SeatsWere)));
		// (its flames: in the order they catch, on or beside a house, a few great and many small)
		int Great = 0, Small = 0;
		bool bOrder = true, bOn = true;
		for (size_t I = 0; I < Seats.size(); ++I)
		{
			const AirCityFire::Blaze::Seat& Seat = Seats[I];
			bOrder = bOrder && Seat.After >= (I ? Seats[I - 1].After : 0.0) && Seat.Size > 0.1 && Seat.Size < 2.5;
			bOn = bOn && (Rows::House(Seat.X, Seat.Y) || Rows::House(Seat.X, Seat.Y + 6.0) || Rows::House(Seat.X, Seat.Y - 6.0));
			Great += Seat.Size > 0.75 ? 1 : 0;
			Small += Seat.Size < 0.6 ? 1 : 0;
		}
		Check(Seats.size() >= 6 && bOrder && bOn && Great >= 1 && Small > Great, "a few great flames and many small, each on a house, in the order they catch", Said("%.0f, %.0f great and %.0f small", static_cast<double>(Seats.size()), Great, Small));
		// (by the river, blown at it)
		Sheet.Now = Sheet.Clean;
		Bank.Begin(8.0, 0.0, 0.6, -0.8, 5u);
		double Over = 0.0;
		for (const AirCityFire::Blaze::Seat& Seat : Bank.Catch(Sheet.Picture(), 100.0, 368.0, 0.0, 120.0)) Over = std::max(Over, Seat.X + 22.0 * Seat.Size - 400.0);
		Burn(Bank, 100.0, 140.0);
		const Told Banked = Tell(368.0, 0.0);
		Check(Bank.Count() == 1 && Banked.Many > 500 && Banked.Wet == 0 && Over < 14.0, "no water burns, and no flame on the bank reaches out over it", Said("%.0f texels, %.0f of water, %.0f m over it at the most", Banked.Many, Banked.Wet, Over));
		// (what is not this picture's)
		Houses::Picture None = Sheet.Picture();
		None.Pixels = nullptr;
		int Box[4] = { 0, 0, 0, 0 };
		const std::vector<uint8_t> Kept = Sheet.Now;
		Never.Begin(std::nan(""), 0.0, 0.0, 0.0, 5u);
		Check(Never.Holds(Sheet.Picture(), 0.0, 0.0, Wide) && !Never.Holds(Sheet.Picture(), 460.0, 0.0, Wide) && !Never.Holds(Sheet.Picture(), std::nan(""), 0.0, Wide) && !Never.Holds(None, 0.0, 0.0, Wide)
			&& Never.Catch(Sheet.Picture(), 1.0, 460.0, 0.0, Wide).empty() && Never.Catch(None, 1.0, 0.0, 0.0, Wide).empty() && Never.Catch(Sheet.Picture(), std::nan(""), 0.0, 0.0, Wide).empty()
			&& Never.Count() == 0 && !Never.Paint(Sheet.Picture(), 0, 5.0, Box) && Kept == Sheet.Now, "a fire that could reach past the picture's edge is not its own, nor one at no place or time", "");
		// (the kit's flames on them, from the side and from straight above: filmed from the side, they are all but gone there)
		auto Strongest = [&](const TheaterFx::Vec& Eye, bool bRule, bool bEarly = false) {
			Recipe Asked = Fx;
			if (!bRule) Asked.Numbers.erase("oil_fires.block.house_above");
			if (bEarly) Asked.Numbers.erase("oil_fires.block.house_above_from");
			TheaterFx::Battle Kit;
			Kit.Setup(&Asked, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
			Kit.SetWind(TheaterFx::Vec(0.0, 0.0, 0.0));
			Kit.SetDrawBeyond(Kit.AirBeyond());
			Kit.SetFilm(true, true);
			std::vector<TheaterFx::Battle::FireSeat> Lit;
			for (const AirCityFire::Blaze::Seat& Seat : Seats) Lit.push_back({ TheaterFx::Vec(Seat.X, Seat.Y, 0.0), Seat.Size, Seat.After });
			Kit.BlockFire(0.0, 900, TheaterFx::Vec(), Wide, "block", Lit);
			const TheaterFx::Battle::View Look = ViewFrom(Eye, TheaterFx::Vec(0.0, 0.0, 0.0));
			for (double T = 0.0; T <= 40.0 + 1e-6; T += 0.1) Kit.Draw(T, Look);
			const size_t Each = TheaterFx::Battle::FilmTold, Per = static_cast<size_t>(Kit.PerPuff());
			double Most = 0.0;
			for (size_t I = 0; I * Each < Kit.Films().size(); ++I)
				for (size_t J = 0; J < Per && Kit.Films()[I * Each] == 1.0f; ++J) Most = std::max(Most, static_cast<double>(Kit.Colours()[(I * Per + J) * 4 + 3]));
			return Most;
		};
		const TheaterFx::Vec Above(0.0, -60.0, 4400.0), Aside(0.0, -4400.0, 1800.0);
		const double Down = Strongest(Above, true), Across_ = Strongest(Aside, true), Was = Strongest(Above, false);
		Check(Across_ > 100.0 && Down < 0.35 * Across_ && Was > 2.0 * Down, "flames filmed from the side are all but gone to an eye straight above them", Said("%.0f of 255 from there, %.0f from the side, %.0f without the rule", Down, Across_, Was));
		// (the camera that rides down with the bombs looks some 45 degrees down at the end)
		const TheaterFx::Vec Ridden(0.0, -1050.0, 1050.0);
		const double Stands = Strongest(Ridden, true), StoodThere = Strongest(Ridden, true, true);
		Check(Stands > 0.85 * Across_ && Stands > 1.1 * StoodThere, "and stand whole to a camera that looks down at them aslant", Said("%.0f of 255, %.0f as before", Stands, StoodThere));
	}

	// Ships Many, each Long by Beam metres with her deck Deck over the sea, bows to the east, alight from end to end: what is
	// drawn of them after Seconds from Away metres to the south and half as high.
	struct Ablaze
	{
		int Pieces = 0, Flames = 0, Smoke = 0;
		double West = 1e9, East = -1e9, Upwind = 0.0, Down = 0.0;    // the flames' middles: along her, and off her middle line either way
		double SmokeWest = 1e9, SmokeEast = -1e9, Top = 0.0; // the smoke within 40 m of her deck along her, and how high it stands
		double Under = 0.0; // how far the smoke reaches into her deck, the empty edge of its picture left out
		int Rounded = 0;    // flames whose foot comes round toward the eye by 2 m or more
		bool bNumbers = true;
	};
	Ablaze AllAlight(const Recipe& Fx, int Many, double Long, double Beam, double Deck, double Seconds, double Away, bool bFilm = true)
	{
		TheaterFx::Battle Kit;
		Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Kit.SetWind(TheaterFx::Vec(0.0, 7.0, 0.0));
		Kit.SetDrawBeyond(Kit.AirBeyond());
		if (bFilm) Kit.SetFilm(true, true);
		const TheaterFx::Battle::View Look = ViewFrom(TheaterFx::Vec(0.0, -Away, 0.5 * Away), TheaterFx::Vec(0.0, 0.0, 0.0));
		for (int K = 0; K < Many; ++K) Kit.ShipFire(0.0, 900 + K, TheaterFx::Vec((K - 0.5 * (Many - 1)) * 900.0, 0.0, Deck), 0.6 * Long, "wall", TheaterFx::Vec(0.5 * Long, 0.0, 0.0), 0.42 * Beam);
		Ablaze Out;
		for (double T = 0.0; T <= Seconds + 1e-6; T += 0.1) Out.Pieces = std::max(Out.Pieces, Kit.Draw(T, Look));
		const std::vector<float>& Films = Kit.Films();
		const size_t Told = TheaterFx::Battle::FilmTold, Per = static_cast<size_t>(Kit.PerPuff());
		for (const TheaterFx::Vec& P : Kit.Points()) Out.bNumbers = Out.bNumbers && std::isfinite(P.X) && std::isfinite(P.Y) && std::isfinite(P.Z);
		for (size_t I = 0; I * Told < Films.size(); ++I)
		{
			TheaterFx::Vec At;
			for (size_t J = 0; J < Per; ++J) At = At + Kit.Points()[I * Per + J] * (1.0 / static_cast<double>(Per));
			double Lowest = 1e9, Near = 1e9, Far = -1e9;
			for (size_t J = 0; J < Per; ++J) Lowest = std::min(Lowest, Kit.Points()[I * Per + J].Z);
			for (size_t J = 0; J < Per; ++J)
			{
				const TheaterFx::Vec& P = Kit.Points()[I * Per + J];
				if (P.Z > Lowest + 0.01) continue;
				Near = std::min(Near, P.Y);
				Far = std::max(Far, P.Y);
			}
			if (Films[I * Told] == 1.0f)
			{
				++Out.Flames;
				Out.Rounded += Far - Near >= 2.0 ? 1 : 0;
				Out.West = std::min(Out.West, At.X);
				Out.East = std::max(Out.East, At.X);
				Out.Upwind = std::max(Out.Upwind, -At.Y);
				Out.Down = std::max(Out.Down, At.Y);
			}
			else if (Films[I * Told] == 2.0f)
			{
				++Out.Smoke;
				Out.Top = std::max(Out.Top, At.Z);
				// (its picture is a square, turned: half its side is how far the middles of its edges lie from its own)
				double Reach = 1e9;
				for (size_t J = Per / 2 + 1; J < Per; ++J) Reach = std::min(Reach, (Kit.Points()[I * Per + J] - At).Length());
				Out.Under = std::max(Out.Under, Deck - (At.Z - 0.75 * Reach)); // (the smoke fills the middle three quarters of it)
				if (At.Z < Deck + 40.0)
				{
					Out.SmokeWest = std::min(Out.SmokeWest, At.X);
					Out.SmokeEast = std::max(Out.SmokeEast, At.X);
				}
			}
		}
		return Out;
	}

	void EndToEnd(const Recipe& Fx)
	{
		std::printf("a ship ablaze from end to end\n");
		const double Half = 0.5 * 260.7, Beam = 31.3;
		const Ablaze Akagi = AllAlight(Fx, 1, 260.7, Beam, 18.0, 90.0, 1500.0);
		Check(Akagi.bNumbers && Akagi.Flames >= 15 && Akagi.West < -0.7 * Half && Akagi.East > 0.3 * Half, "a carrier's flames run along her deck", Said("%.0f flames from %.0f to %.0f m", Akagi.Flames, Akagi.West, Akagi.East));
		Check(Akagi.West > -1.05 * Half && Akagi.East < 0.75 * Half && Akagi.Upwind < 0.5 * Beam + 4.0 && Akagi.Down < 0.5 * Beam + 14.0, "and none stands off her, but as the wind leans it", Said("%.1f m off her middle line upwind, %.1f m down it", Akagi.Upwind, Akagi.Down));
		Check(Akagi.SmokeEast - Akagi.SmokeWest > Half, "her smoke rises off her length, not off one spot", Said("%.0f m of her", Akagi.SmokeEast - Akagi.SmokeWest));
		Check(Akagi.Under < 0.1 && Akagi.Rounded >= Akagi.Flames / 2, "from above no smoke is cut by her deck, and her flames have no straight foot", Said("%.2f m into it, %.0f of %.0f flames rounded", Akagi.Under, Akagi.Rounded, Akagi.Flames));
		const Ablaze Early = AllAlight(Fx, 1, 260.7, Beam, 18.0, 5.0, 1500.0);
		Check(Early.Top < 0.5 * Akagi.Top && Akagi.Top > 150.0, "it grows from her deck as the eye watches", Said("%.0f m high after 5 s, %.0f m after 90", Early.Top, Akagi.Top));
		const Ablaze Destroyer = AllAlight(Fx, 1, 118.5, 10.8, 5.0, 90.0, 1500.0);
		Check(Destroyer.bNumbers && Destroyer.Upwind < 0.5 * 10.8 + 4.0 && Destroyer.Down < 0.5 * 10.8 + 8.0 && Destroyer.West > -1.1 * 59.0 && Destroyer.East < 59.0, "a destroyer's keeps to her too", Said("%.0f flames, %.1f m off her middle line upwind, %.1f m down it", Destroyer.Flames, Destroyer.Upwind, Destroyer.Down));
		const Ablaze Drawn = AllAlight(Fx, 1, 260.7, Beam, 18.0, 30.0, 1500.0, false);
		Check(Drawn.bNumbers && Drawn.Flames + Drawn.Smoke == 0 && Drawn.Pieces > 0, "without the filmed fire she has the old round one", Said("%.0f pieces", Drawn.Pieces));
		// (Midway's four carriers at once, all old enough that each has her whole column)
		const Ablaze Four = AllAlight(Fx, 4, 260.7, Beam, 18.0, 160.0, 4000.0);
		TheaterFx::Battle Kit;
		Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Check(Four.Pieces <= Kit.Room() / 2, "four carriers alight at once leave the kit half its room", Said("%.0f pieces at the most of %.0f, %.0f for one", Four.Pieces, Kit.Room(), Akagi.Pieces));
	}

	// ---- A recorded raid ----

	void Play(const std::string& Path, const std::string& Towns, const Recipe& Fx)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Path, Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			Check(false, "read " + Path, Error);
			return;
		}
		std::printf("%s\n", Rec.Key.c_str());
		// (the scene's own setting up, as air_bomb_eye_test has it)
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		const std::shared_ptr<const AirGround::BoardLand> Land =
			Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : std::shared_ptr<const AirGround::BoardLand>();
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		AirSky::Placing Place = AirFeed::PlacingOf(Rec.Board, Rec.Views.front().Groups, Rec.Seed);
		if (Land && !Land->IsEmpty())
		{
			Place.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
			Place.GroundTop = AirGround::BoardLand::LandHigh;
		}
		Place.bBreak = AirFeed::BreakOver(Rec.Board, Rec.Views.front().Groups);
		const AirSky::Field Sky = AirSky::Lay(Rec.Board.Cloud, Place);
		Show.CloudTop = Sky.DeckTop;
		std::unique_ptr<AirLand::Painter> Painter;
		Close Quarter; // (the target seen close, as AirBattleTown.cpp paints it: item 154)
		Vec Sunny;
		AirLand::Frame Ground;
		if (Land && !Land->IsEmpty())
		{
			AirLand::Place P;
			P.AimX = Rec.Board.TargetX;
			P.AimY = Rec.Board.TargetY;
			P.NorthX = Rec.Board.NorthX;
			P.NorthY = Rec.Board.NorthY;
			P.Terrain = Rec.Board.Terrain.empty() ? "plains" : Rec.Board.Terrain;
			P.Name = Rec.Board.PlaceName;
			P.Month = Rec.Board.Month + 1;
			P.Seed = Rec.Seed;
			P.Land = Rec.Board.Land;
			P.Rivers = Rec.Board.Rivers;
			P.Latitude = Rec.Board.Latitude;
			P.Longitude = Rec.Board.Longitude;
			P.bStreets = true; // (as AAirBattle::PaintLand asks: AIR-SCENE.md item 172)
			AirLand::SunAt(Rec.Board.Latitude, P.Month, 12.5, P.NorthX, P.NorthY, P.SunX, P.SunY, P.SunZ);
			Sunny = Vec(P.SunX, P.SunY, P.SunZ);
			Painter = std::make_unique<AirLand::Painter>(P, Towns);
			Ground = AirLand::Frames(P).front();
			Quarter.Paint(*Painter, AirLand::TownFrame(P), true);
			const AirLand::Frame& Q = Quarter.Frame;
			const double Cells = 512.0;
			Check(Q.Step == 2.0 && std::fmod(Q.X0 - Ground.X0, Cells) == 0.0 && std::fmod(Q.Y0 - Ground.Y0, Cells) == 0.0 && Ground.Holds(Q.X0, Q.Y0) && Ground.Holds(Q.X1() - 1.0, Q.Y1() - 1.0)
				&& Q.Holds(P.AimX, P.AimY), "the target's close picture lies on the near one's own cells, the aim in it", Said("%.0f m square", Q.X1() - Q.X0));
		}
		AirDesk::Desk Desk;
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		const int Mine = Desk.MySideIndex();
		AirDesk::Clock Clock;
		Clock.Speed = 1.0;
		Clock.SetRealPace(true);
		AirDesk::BombEye Bombs;
		// (the scene's: with the filmed fire on fires that go from house to house, item 153, and with it off the round ones)
		AirCityFire::City City, Plain;
		City.Begin(Rec.Seed, AirCityFire::Tune::Blocks());
		Plain.Begin(Rec.Seed);
		AirCityFire::Blaze Blaze;
		if (Painter) Blaze.Begin(Ground, AirSky::Wind.X, AirSky::Wind.Y, static_cast<uint32_t>(Rec.Seed));
		std::vector<uint8_t> Picture(Painter ? static_cast<size_t>(Ground.W) * static_cast<size_t>(Ground.H) * 4 : 0, static_cast<uint8_t>(110));
		AirCityFire::Houses Lots;
		Lots.Begin(AirSky::Wind.X, AirSky::Wind.Y, Sunny.X, Sunny.Y, static_cast<uint32_t>(Rec.Seed));
		size_t PlainLit = 0;
		int Alight = 0, OnQuarter = 0, Glowed = 0;
		AirDesk::TimeCut Cut;
		// (the look back itself; the same with his hand never long off the camera; the same with his hand on it a second in)
		AirLookBack Back, Busy, Touched;
		TheaterFx::Battle Kit;
		Kit.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Kit.SetWind(TheaterFx::Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
		Kit.SetDrawBeyond(Kit.AirBeyond());
		// (the same fires with the filmed fire on: the row "flyGroundFire", item 151)
		TheaterFx::Battle Film;
		Film.Setup(&Fx, +[](void*, double, double) { return 0.0; }, nullptr, 7u);
		Film.SetWind(TheaterFx::Vec(AirSky::Wind.X, AirSky::Wind.Y, 0.0));
		Film.SetDrawBeyond(Film.AirBeyond());
		Film.SetFilm(true, true);
		int FilmPieces = 0, FilmBombed = 0, FlamesSeen = 0, LookFrames = 0;
		double LastHit = 0.0;
		const auto Seen = [&Sky](const Vec& A, const Vec& B) {
			if (Sky.DeckTop <= 0.0) return true;
			const double Mid = 0.5 * (Sky.Base + Sky.Top);
			if ((A.Z - Mid) * (B.Z - Mid) >= 0.0) return true;
			const Vec Cross = A + (B - A) * ((A.Z - Mid) / (A.Z - B.Z));
			return Sky.DeckAt(Cross.X, Cross.Y) <= 0.0;
		};
		const double Scale = std::max(0.1, Rec.Board.Scale), Real = 1.0 / 30.0;
		size_t Taken = 0;
		auto TakeNext = [&]() {
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
		};
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T;
		while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
		Show.Advance(T);
		Show.Effects.clear();
		size_t Lit = 0;
		int Hits = 0, Built = 0, Shots = 0, Frames = 0, HersIn = 0, CityIn = 0, Clear = 0, Together = 0, Pieces = 0, Company = 0;
		double ShotReal = 0.0, Jump = 0.0, Fast = 0.0, WindAt = -1.0, HersOff = 0.0, FirstHit = -1.0, TouchedReal = 0.0, Dark = 0.0;
		double SmallAt = 0.0, HighSeen = 0.0, HighEnd = 0.0;
		bool bBusy = false;
		Vec EyeWas, HersWas;
		bool bWasOn = false;
		std::string Where;
		TheaterFx::Battle::View Look;
		while (T < EndT - 1e-9)
		{
			Clock.bStrike = Show.StrikeOn() || Back.On();
			std::string Tag;
			const double Asked = Clock.Step(Real, Desk.Head(), Scale, Tag);
			const double Run = Cut.Step(Asked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Real, Scale);
			if (Run <= 0.0 && Desk.Head().bOver) break;
			T = std::min(EndT, T + Run);
			while (Taken < Rec.Views.size() && Rec.Views[Taken].Head.T <= T + 1.0 + 1e-9) TakeNext();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			const double Air = Show.AirNow();
			Bombs.Watch(Show, Mine);
			if (Desk.Head().bWinding && WindAt < 0.0) WindAt = Air;
			AirLookBack::Told Now;
			Now.Real = Run > 0.0 ? Real : 0.0;
			Now.QuietFor = 100.0;
			Now.bFree = Bombs.Now().What == AirDesk::BombEye::Part::None && Cut.Cover() <= 0.0;
			Now.bHomeward = Desk.Head().bWinding;
			Now.Seen = Seen;
			Back.Watch(Show, Mine, City, Now);
			AirLookBack::Told Hand = Now;
			Hand.QuietFor = AirLookBack::QuietS - 1.0;
			Busy.Watch(Show, Mine, City, Hand);
			bBusy = bBusy || Busy.On();
			Hand = Now;
			Hand.bFree = Now.bFree && TouchedReal < 1.0;
			Touched.Watch(Show, Mine, City, Hand);
			TouchedReal += Touched.On() ? Real : 0.0;
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind != AirShow::FxKind::BombHit) continue;
				++Hits;
				if (FirstHit < 0.0) FirstHit = Air;
				LastHit = Air;
				const std::string OnWhat = E.What == "water" ? "water" : Painter ? AirLand::BurstsOn(Painter->What(E.At.X, E.At.Y)) : "earth";
				Built += OnWhat == "town" ? 1 : 0;
				City.Struck(Air, E.At.X, E.At.Y, E.Size > 0.0 ? E.Size : 250.0, OnWhat);
				Plain.Struck(Air, E.At.X, E.At.Y, E.Size > 0.0 ? E.Size : 250.0, OnWhat);
			}
			Show.Effects.clear();
			for (; Lit < City.Fires().size() && City.Fires()[Lit].LitAt <= Air; ++Lit)
			{
				const AirCityFire::Fire& F = City.Fires()[Lit];
				// (the coarse town's fires, the row "flySharpTown" off; and the scene's own with it on, on the picture that holds it)
				std::vector<AirCityFire::Blaze::Seat> Seats;
				if (Painter) Seats = Blaze.Catch(*Painter, Air, F.X, F.Y, F.Across);
				if (Seats.empty()) continue;
				++Alight;
				if (Lots.Holds(Quarter.Picture(), F.X, F.Y, F.Across))
				{
					Seats = Lots.Catch(Quarter.Picture(), Air, F.X, F.Y, F.Across);
					++OnQuarter;
				}
				std::vector<TheaterFx::Battle::FireSeat> Houses;
				for (const AirCityFire::Blaze::Seat& Seat : Seats) Houses.push_back({ TheaterFx::Vec(Seat.X, Seat.Y, 0.0), Seat.Size, Seat.After });
				Film.BlockFire(Air, 143000 + F.Number, TheaterFx::Vec(F.X, F.Y, 0.0), F.Across, "block", Houses);
			}
			for (; PlainLit < Plain.Fires().size() && Plain.Fires()[PlainLit].LitAt <= Air; ++PlainLit)
			{
				const AirCityFire::Fire& F = Plain.Fires()[PlainLit];
				Kit.OilFire(Air, 143000 + F.Number, TheaterFx::Vec(F.X, F.Y, 0.0), F.Across, "city");
			}
			for (size_t Which = 0; Which < Blaze.Count(); ++Which)
			{
				int Box[4] = { 0, 0, 0, 0 };
				Blaze.Paint(Which, Air, Picture.data(), true, Box);
			}
			for (size_t Which = 0; Which < Lots.Count(); ++Which)
			{
				int Box[4] = { 0, 0, 0, 0 };
				if (!Lots.Paint(Quarter.Picture(), Which, Air, Box) || !Back.On()) continue;
				int Now_ = 0;
				for (size_t I = 3; I < Quarter.Now.size(); I += 4) Now_ += Quarter.Now[I] < 128 ? 1 : 0;
				Glowed = std::max(Glowed, Now_);
			}
			const AirDesk::BombEye::Shot& Shot = Back.Now();
			if (Back.On())
			{
				++Frames;
				ShotReal += Real;
				Fast = std::max(Fast, Run / Real);
				Dark = std::max(Dark, Cut.Cover());
				Together += Bombs.Now().What != AirDesk::BombEye::Part::None ? 1 : 0;
				if (!bWasOn)
				{
					++Shots;
					Check(Shot.bCut, "the look back begins as a cut", "");
				}
				Vec Hers;
				bool bHers = false;
				double X = 0.0, Y = 0.0;
				int Seen_ = 0;
				for (const AirShow::PlaneOut& P : Show.Planes())
				{
					if (P.Key == Shot.Plane) { Hers = P.At; bHers = P.bShown && !P.bFalling; }
					Seen_ += P.bShown && !P.bFighter && !P.bFalling && InPicture(Shot.Eye, Shot.Look, Shot.Lens, P.At, X, Y) && std::fabs(X) < 1.0 && std::fabs(Y) < 1.0 ? 1 : 0;
				}
				Company = std::max(Company, Seen_);
				HersIn += !bHers || (InPicture(Shot.Eye, Shot.Look, Shot.Lens, Hers, X, Y) && std::fabs(X) < 0.75 && std::fabs(Y) < 0.8) ? 1 : 0;
				if (bHers) HersOff = std::sqrt((Hers - Shot.Eye).Dot(Hers - Shot.Eye));
				int In = 0;
				for (const AirCityFire::Fire& F : City.Fires())
				{
					double Fx_ = 0.0, Fy = 0.0;
					In += InPicture(Shot.Eye, Shot.Look, Shot.Lens, Vec(F.X, F.Y, 0.0), Fx_, Fy) && std::fabs(Fx_) < 1.0 && std::fabs(Fy) < 1.0 ? 1 : 0;
				}
				CityIn += In * 3 >= static_cast<int>(City.Fires().size()) * 2 ? 1 : 0;
				Clear += Seen(Shot.Eye, Shot.Look) ? 1 : 0;
				if (bWasOn && bHers)
				{
					const Vec Step = (Shot.Eye - EyeWas) - (Hers - HersWas);
					Jump = std::max(Jump, std::sqrt(Step.Dot(Step)));
				}
				EyeWas = Shot.Eye;
				HersWas = Hers;
				if (!bWasOn)
				{
					const Vec Off = Shot.Look - Shot.Eye;
					Where = Said("%.1f km from the fires, %.1f km up, looking %.0f degrees down, she %.0f m off", std::hypot(Off.X, Off.Y) / 1000.0, Shot.Eye.Z / 1000.0, std::atan2(-Off.Z, std::hypot(Off.X, Off.Y)) * 180.0 / Pi, HersOff);
				}
			}
			bWasOn = Back.On();
			// (the kit's room, drawn from the shot, else from over the raid's target)
			const Vec From = Back.On() ? Shot.Eye : Vec(Rec.Board.TargetX, Rec.Board.TargetY - 5000.0, 5000.0), To = Back.On() ? Shot.Look : Vec(Rec.Board.TargetX, Rec.Board.TargetY, 0.0);
			Look = ViewFrom(TheaterFx::Vec(From.X, From.Y, From.Z), TheaterFx::Vec(To.X, To.Y, To.Z));
			if (Lit > 0)
			{
				FilmPieces = std::max(FilmPieces, Film.Draw(Air, Look));
				if (Air < LastHit + 30.0) FilmBombed = FilmPieces; // (while the bombs' own dust still hangs)
				if (Back.On())
				{
					int Flames = 0;
					for (size_t I = 0; I < Film.Films().size(); I += TheaterFx::Battle::FilmTold) Flames += Film.Films()[I] == 1.0f ? 1 : 0;
					++LookFrames;
					FlamesSeen += Flames >= 5 * Alight ? 1 : 0;
				}
				Pieces = std::max(Pieces, Kit.Draw(Air, Look));
				// (how high the smoke stands: the highest point drawn)
				double Top = 0.0;
				for (const TheaterFx::Vec& P : Kit.Points()) Top = std::max(Top, P.Z);
				if (SmallAt <= 0.0 && !Plain.Fires().empty() && Air > Plain.Fires().front().LitAt + 4.0) SmallAt = Top;
				if (Back.On()) HighSeen = Top;
				HighEnd = Top;
			}
		}
		std::printf("  %d bombs, %d on houses; %zu fires; the first bomb at %.0f air s, the fight winds down at %.0f, the end at %.0f\n", Hits, Built, City.Fires().size(), FirstHit, WindAt, Show.AirNow());
		if (City.Fires().size() < static_cast<size_t>(AirLookBack::FiresLeast))
		{
			Check(Shots == 0 && Touched.From < 0.0, "no look back where nothing burns", "");
			return;
		}
		std::printf("  the look back: air %.0f to %.0f s, %.1f real s; %s; %d bombers in the picture\n", Back.From, Back.Till, ShotReal, Where.c_str(), Company);
		Check(City.Fires().size() >= std::min<size_t>(static_cast<size_t>(Built) / 25, 8), "the city burns", Said("%.0f fires for %.0f bombs on houses", static_cast<double>(City.Fires().size()), Built));
		// (What says river of a bridge too, and soot may lie on a bridge's end: water is what is bluer than it is red)
		const auto Watery = [&](double AtX, double AtY)
		{
			AirLand::Frame One;
			One.W = One.H = 1;
			One.Step = 2.0;
			One.X0 = AtX - 1.0;
			One.Y0 = AtY - 1.0;
			uint8_t Ink[4] = { 0, 0, 0, 0 };
			float High = 0.0f;
			Painter->PaintRows(One, 0, 1, Ink, &High);
			return Ink[2] > Ink[0] + 4;
		};
		int Black = 0, Wet = 0;
		for (size_t I = 0; I < Picture.size(); I += 4)
		{
			if (Picture[I] == 110 && Picture[I + 1] == 110 && Picture[I + 2] == 110) continue;
			const int K = static_cast<int>(I / 4 % static_cast<size_t>(Ground.W)), J = static_cast<int>(I / 4 / static_cast<size_t>(Ground.W));
			// (on the river: a texel of it with nothing but river round it. One on the bank is half quay, and painted so)
			bool bRiver = true;
			const int Round[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
			for (const int (&By)[2] : Round)
			{
				const int On = Painter->What(Ground.X0 + (K + By[0] + 0.5) * Ground.Step, Ground.Y1() - (J + By[1] + 0.5) * Ground.Step);
				bRiver = bRiver && (On == 0 || On == 3);
			}
			++Black;
			Wet += bRiver && Watery(Ground.X0 + (K + 0.5) * Ground.Step, Ground.Y1() - (J + 0.5) * Ground.Step) ? 1 : 0;
		}
		Check(Black > 100 * Alight && Wet == 0 && Alight * 10 >= static_cast<int>(City.Fires().size()) * 8, "whole blocks of it, and none of the river", Said("%.1f hectares by the end, %.0f fires, %.0f texels of %.0f on water", Black * Ground.Step * Ground.Step / 10000.0, Alight, Wet, Black));
		if (OnQuarter > 0)
		{
			int Burnt = 0, InWater = 0;
			for (size_t I = 0; I < Quarter.Now.size(); I += 4)
			{
				if (std::equal(&Quarter.Now[I], &Quarter.Now[I] + 4, &Quarter.Clean[I])) continue;
				++Burnt;
				const int K = static_cast<int>(I / 4 % static_cast<size_t>(Quarter.Frame.W)), J = static_cast<int>(I / 4 / static_cast<size_t>(Quarter.Frame.W));
				bool bRiver = true;
				const int Round[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
				for (const int (&By)[2] : Round)
				{
					const int On = Painter->What(Quarter.Frame.X0 + (K + 2 * By[0] + 0.5) * Quarter.Frame.Step, Quarter.Frame.Y1() - (J + 2 * By[1] + 0.5) * Quarter.Frame.Step);
					bRiver = bRiver && (On == 0 || On == 3);
				}
				InWater += bRiver && Watery(Quarter.Frame.X0 + (K + 0.5) * Quarter.Frame.Step, Quarter.Frame.Y1() - (J + 0.5) * Quarter.Frame.Step) ? 1 : 0;
			}
			Check(OnQuarter * 10 >= Alight * 7 && Burnt > 1500 * OnQuarter && InWater == 0, "seen close, most fires are on the target's own picture, whole streets of it burnt and none of the river", Said("%.0f fires of %.0f, %.1f hectares by the end, %.0f texels on water", OnQuarter, Alight, Burnt * 4.0 / 10000.0, InWater));
			Check(Glowed > 60 * OnQuarter, "its houses glow while the camera looks back", Said("%.0f texels brightly, %.0f a fire", Glowed, static_cast<double>(Glowed) / OnQuarter));
		}
		Check(Pieces > 0 && Pieces <= Kit.Room() * 6 / 10, "the fires leave the kit room for the rest", Said("%.0f pieces at the most of %.0f", Pieces, Kit.Room()));
		Check(FilmPieces > 0 && FilmBombed <= Film.Room() / 2 && FilmPieces <= Film.Room() * 8 / 10, "and so do the filmed ones, the more so while the bombs' own dust hangs", Said("%.0f pieces then, %.0f at the most of %.0f", FilmBombed, FilmPieces, Film.Room()));
		Check(LookFrames > 0 && FlamesSeen == LookFrames, "filmed flames stand in the look back on every frame, five a fire at the least", Said("%.0f of %.0f frames", FlamesSeen, LookFrames));
		Check(SmallAt < 0.35 * HighSeen && HighSeen > 350.0 && HighEnd > HighSeen, "their smoke starts low, stands high as the raid looks back, and climbs on to the end", Said("%.0f m after 4 s, %.0f m in the look back, %.0f m at the end", SmallAt, HighSeen, HighEnd));
		Check(Shots == 1 && Together == 0 && Dark <= 0.0, "one look back, never over the bomb run's own shots nor behind a cut's black", Said("%.0f, %.0f frames together", Shots, Together));
		Check(!bBusy && Busy.From < 0.0, "none while his hand was on the camera a moment ago", "");
		Check(Touched.Over() && !Touched.On() && TouchedReal > 0.9 && TouchedReal < 1.2, "a hand on the camera ends it at once, and for good", Said("%.2f real s", TouchedReal));
		Check(ShotReal > AirLookBack::HoldS - 0.2 && ShotReal < AirLookBack::HoldS + 0.2 && Fast < 1.01, "for its seconds, at the player's own pace", Said("%.1f real s, %.2f battle s a second at the most", ShotReal, Fast));
		Check(HersIn == Frames && CityIn == Frames && Clear == Frames, "the bomber and the burning city in the picture on every frame, no cloud between", Said("%.0f, %.0f and %.0f of %.0f", HersIn, CityIn, Clear, Frames));
		Check(Jump < 1.5, "the eye holds steady on her", Said("%.2f m a frame against her at the most", Jump));
	}

	// ---- The scene's side, read from its source ----

	size_t Count(const std::string& Text, const std::string& What)
	{
		size_t N = 0;
		for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++N;
		return N;
	}

	/** The body of the function whose definition starts with Head: to the first brace at a line's start. */
	std::string Body(const std::string& Text, const std::string& Head)
	{
		const size_t From = Text.find(Head);
		return From == std::string::npos ? std::string() : Text.substr(From, Text.find("\n}", From) - From);
	}

	void Source(const std::string& Root)
	{
		std::printf("the scene's side, from its source (%s)\n", Root.c_str());
		std::string Rules, Ship, Scene, City;
		if (!ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship) || !ReadText(Root + "/Battle/AirBattle.cpp", Scene) || !ReadText(Root + "/Battle/AirBattleCity.cpp", City))
		{
			Check(false, "read the scene's source", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyCityBurns\"), TEXT(\"The city burns after the bombs\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoCityBurns\"), false, TEXT(\"TheaterAirCityBurns\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyCityBurns\"), EKind::LandRule") == 1 && Count(City, "return FLandLive::RuleNow(TEXT(\"flyCityBurns\"));") == 1, "the row flyCityBurns on the card and in the ship list, read by the air battle", "");
		Check(Count(Rules, "{ TEXT(\"flyGroundFire\"), TEXT(\"Filmed fire on the ground and on ships\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoGroundFire\"), false, TEXT(\"TheaterAirGroundFire\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyGroundFire\"), EKind::LandRule") == 1 && Count(Scene, "S.GroundFireOn = FLandLive::RuleNow(TEXT(\"flyGroundFire\")) ? 1 : 0;") == 1, "the row flyGroundFire on the card and in the ship list, read by the air battle", "");
		const size_t Begun = Scene.find("if (GroundFx->Begin(Root,"), Asked = Scene.find("GroundFx->SetFilm(true, S.bFilmWater);"), Raised = Scene.find("\tRaise();", Begun);
		Check(Begun < Asked && Asked < Raised && Raised != std::string::npos && Count(Scene, "if (S.GroundFireOn == 1)") == 2 && Count(Scene, "GroundFx->SetFilm(") == 1 && Count(Scene, "Effects->OfferFilmFires(FBattleEffects::EFilmFires::Air);") == 1, "the ground's kit alone takes the sea's film, after it begins and before anything is lit in it", "");
		// (item 152: a ship burnt whole and the finer ships, both asked for before the ships are laid)
		std::string Stage, Sea;
		ReadText(Root + "/Battle/AirStage.cpp", Stage);
		ReadText(Root + "/Battle/SeaBattle.cpp", Sea);
		const std::string Lay = Body(Scene, "void AAirBattle::Raise()");
		const size_t WholeAt = Lay.find("Stage->SetWholeFires(FLandLive::RuleNow(TEXT(\"flyGroundFire\")));"), FineAt = Lay.find("Stage->SetFineShips(true, 2, !ShotFolder.IsEmpty(), false, true, bPlates);"), LaidAt = Lay.find("Stage->SetShips(Ships);");
		Check(WholeAt < FineAt && FineAt < LaidAt && LaidAt != std::string::npos && Count(Lay, "if (FLandLive::RuleNow(TEXT(\"flyFineShips\")))") == 1, "ships burnt whole and the finer ships are asked for before the ships are laid", "");
		// (the fleet action asks for it by its own row alone, seastruck: SEA-STRUCK.md)
		Check(Count(Sea, "SetWholeFires") == 1 && Count(Sea, "Stage->SetWholeFires(bStruck, bStruck);") == 1 && Count(Stage, "bWholeFires") == 1 && Count(Stage, "Ship->Booms = bWhole ? 0 : -1;") == 1, "and the fleet action's ships burn as its own row seastruck says", "");
		Check(Count(Rules, "{ TEXT(\"flyFineShips\"), TEXT(\"Detailed ships under the bombers\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoFineShips\"), false, TEXT(\"TheaterAirFineShips\") }") == 1
			&& Count(Ship, "{ TEXT(\"flyFineShips\"), EKind::LandRule") == 1, "the row flyFineShips on the card and in the ship list", "");
		const std::string Tick = Body(Scene, "void AAirBattle::Tick("), Aim = Body(Scene, "bool AAirBattle::BombEyeAim("), Play_ = Body(Scene, "void AAirBattle::PlayEffects()");
		Check(Count(Body(Scene, "bool AAirBattle::BeginReplay("), "\tCityRead();") == 1 && Count(Body(Scene, "bool AAirBattle::BeginLiveCall("), "\tCityRead();") == 1, "read once as each battle opens, a recording's and a live one's", "");
		const size_t Bombs = Tick.find("S.BombEye.Watch("), Look = Tick.find("CityLook(Real, Clocked > 0.0);"), Effects = Tick.find("\tPlayEffects();");
		Check(Bombs < Look && Look < Effects && Effects != std::string::npos && Count(Tick, "S.Clock.bStrike = (S.Show.StrikeOn() && !S.BombEye.Enough()) || S.LookBack.On() || S.ShipFilm.On() || S.BombEye.Stays();") == 1, "the look back watched after the bomb run's eye and before the effects are cleared, the clock at the player's pace while it is on", "");
		Check(Count(Play_, "CityStruck(Now, E.At.X, E.At.Y, E.Size > 0.0 ? E.Size : 250.0, Struck);") == 1 && Play_.find("CityFires(Now);") > Play_.find("S.Show.Effects.clear();") && Count(Play_, "CityFires(Now);") == 1, "every bomb that lands asked, and the fires lit each frame", "");
		Check(Count(Aim, "S.LookBack.GiveUp();") == 1 && Count(Scene, "if ((S.bBombEye || S.bCityBurns || S.bShipFilm) && BombEyeAim(Real))") == 1, "laid as the bomb run's eye is, and given up at a hand on the camera", "");
		Check(Count(City, "= 143000 + Fire.Number;") == 1 && Count(City, "Kit->OilFire(Id, At, static_cast<float>(Fire.Across), TEXT(\"city\"));") == 1 && Count(City, "Kit->BlockFire(Id, At, static_cast<float>(Fire.Across), TEXT(\"block\"), Houses);") == 1 && Count(City, "GroundKit()") == 1,
			"lit in the ground's own kit, a \"city\" fire or with the filmed fire a \"block\"", std::to_string(Count(City, "GroundKit()")));
		// (item 153: from house to house only with both rows on, on the painted ground's own pixels, each fire's box alone sent)
		Check(Count(City, "S.bCityBlocks = S.bCityBurns && FLandLive::RuleNow(TEXT(\"flyGroundFire\"));") == 1 && Count(City, "S.bCityBlocks ? AirCityFire::Tune::Blocks() : AirCityFire::Tune()") == 1 && Count(City, "if (!S.bCityBlocks)") == 1
			&& Count(City, "\tif (!CityPicture())\n\t{\n\t\treturn;") == 1 && Count(City, "UpdateBoxAll(LandPictures[0], LandNear, Box[0], Box[1], Box[2], Box[3], 3);") == 1, "from house to house with the filmed fire alone, painted on the near picture", "");
		// (item 154: the target seen close; painted after the take-off's field, laid before anything burns, its fires its own)
		std::string Near, Content;
		ReadText(Root + "/Battle/AirBattleTown.cpp", Near);
		ReadText(Root + "/../../Tools/build_content.py", Content);
		Check(Count(Rules, "{ TEXT(\"flySharpTown\"), TEXT(\"The target seen close\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoSharpTown\"), false, TEXT(\"TheaterAirSharpTown\") }") == 1
			&& Count(Ship, "{ TEXT(\"flySharpTown\"), EKind::LandRule") == 1 && Count(City, "S.bSharpTown = FLandLive::RuleNow(TEXT(\"flySharpTown\"));") == 1, "the row flySharpTown on the card and in the ship list, read as the battle opens", "");
		const std::string Step = Body(Near, "void AAirBattle::TownStep()"), Lit = Body(City, "void AAirBattle::CityFires(");
		const size_t Home = Tick.find("\tHomeStep();"), TownAt = Tick.find("\tTownStep();"), DrawAt = Tick.find("\tDraw(Real);");
		Check(Home < TownAt && TownAt < DrawAt && DrawAt != std::string::npos && Count(Step, "if (!S.bSharpTown || S.bTownGone || TownPicture)") == 1 && Count(Step, "!bHomeDone && (!HomeMade.IsValid() || HomeMaking())") == 1
			&& Count(Step, "if (S.CityBlaze.Count() > 0)") == 1 && Count(Step, "EParallelForFlags::BackgroundPriority") == 2, "painted after the take-off's field, at the background's priority, and left out where fires burn already", "");
		Check(Lit.find("S.CityHouses.Holds(TownMade->Picture(), Fire.X, Fire.Y, Fire.Across)") < Lit.find("S.CityBlaze.Catch(") && Count(Lit, "TownSend(Box);") == 1 && Count(Body(Scene, "void AAirBattle::ScarLand("), "TownScar(X, Y, Kilograms);") == 1,
			"a fire it holds burns its houses, any other the near picture's, and a bomb leaves its hole on both", "");
		Check(Count(Near, "M_AirTown.M_AirTown") == 1 && Count(Content, "(\"M_AirTown\", build_air_town_or_tell)") == 1 && Count(Content, "m = new_material(\"M_AirTown\")") == 1, "its light is M_AirTown's, built with the rest of the content", "");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source")
	{
		Source(Argv[2]);
		std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
		return Failed ? 1 : 0;
	}
	if (Argc < 4)
	{
		std::fprintf(stderr, "usage: air_city_burn_test <towns.json> <battle-fx.json> <recording.json> ...\n       air_city_burn_test --source <Source/TheaterCommand>\n");
		return 2;
	}
	std::string Towns, Text, Why;
	LandJson::Json Whole;
	if (!ReadText(Argv[1], Towns) || !ReadText(Argv[2], Text) || !LandJson::Parse(Text, Whole, Why))
	{
		std::fprintf(stderr, "cannot read %s or %s: %s\n", Argv[1], Argv[2], Why.c_str());
		return 2;
	}
	Recipe Fx;
	Fx.Walk(Whole, "");
	Choice();
	Filmed(Fx);
	HouseToHouse(Fx);
	HouseByHouse(Fx);
	EndToEnd(Fx);
	for (int I = 3; I < Argc; ++I) Play(Argv[I], Towns, Fx);
	std::printf("%s\n", Failed ? "SOME CHECKS FAILED" : "ALL CHECKS PASSED");
	return Failed ? 1 : 0;
}
