// What a hit on a ship shows in a sea battle, and a ship lost to fire that runs on (release 2, the row "seastruck",
// -TheaterSeaStruck=1; the owner, 24 December 2026, on all graphics: "Make it look great"): the game's own effects kit and its
// recipe with the sea's overlay (battle-fx-sea-struck.json), no engine:
//
//   - every size the looks table (Content/Data/Battle/fates.json) throws at a ship at sea has its ball of fire, wider the
//     bigger the gun, and is seen from as far off as a sea battle is watched;
//   - on a ship at full speed its smoke is born with her way on it and loses it to the air: it hangs together between the place
//     where it burst and the ship, never ahead of her and never all of it back where she was;
//   - on a ship that lies still, and with none told, every frame is the same to the byte;
//   - a fire that runs along a ship goes where she goes, on her deck and nowhere else, while she slows and turns, with flames in
//     every frame; its smoke is left astern; told that she lies where she lay, it is the fire it was, to the byte;
//   - the hole a hit leaves smokes on for the better part of a minute, out of the ship and never from where she was; and no
//     smoke of a hit ever goes out at once: what is seen of it goes down a little at a time until there is none;
//   - a ship whose magazine goes up shows it by her own length, its cloud taller than she is long, for more than a minute, and
//     is torn in two there (Battle/ShipTorn.h): each part stands up on its torn end and slides under, with no jump in it;
//   - three times the hits of the worst recorded battle, while two ships burn, stay within what the kit has room for;
//   - and that the scene lays and calls all this (--source).
//
//     Tools/sea_fire/run.sh [out folder]
//     sea_struck_test <the project's folder>
#include "../fx_lamps/fx_lamps_recipe.h"
#include "Battle/ShipTorn.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	int Failed = 0;
	void Check(bool bOk, const std::string& What, const std::string& Measured = std::string())
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Measured.empty() ? "" : ": ", Measured.c_str());
		Failed += bOk ? 0 : 1;
	}
	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Text[256];
		std::snprintf(Text, sizeof(Text), Form, A, B, C, D);
		return Text;
	}
	std::string ReadAll(const std::string& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		std::stringstream Text;
		Text << File.rdbuf();
		return Text.str();
	}
	bool Read(const std::string& Path, LandJson::Json& Out)
	{
		std::string Error;
		if (LandJson::Parse(ReadAll(Path), Out, Error))
		{
			return true;
		}
		std::printf("%s: %s\n", Path.c_str(), Error.c_str());
		return false;
	}

	double Flat(void*, double, double) { return 0.0; }

	Battle::View Looking(const Vec& Eye, const Vec& At)
	{
		Battle::View V;
		V.Eye = Eye;
		V.Forward = (At - Eye).Unit(Vec(1.0, 0.0, 0.0));
		V.Right = Vec(-V.Forward.Y, V.Forward.X, 0.0).Unit(Vec(0.0, 1.0, 0.0));
		V.Up = V.Forward.Cross(V.Right);
		V.Up = V.Up.Z < 0.0 ? V.Up * -1.0 : V.Up;
		V.PixelsPerRadian = 1700.0;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Vec(0.0, 0.0, 1.0));
		return V;
	}

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, const Vec& Wind, int Seed = 23)
	{
		Kit.Setup(&Recipe, &Flat, nullptr, Seed);
		Kit.SetSrgbBytes(true);
		Kit.SetWind(Wind);
		Kit.SetFilm(true, true);
	}

	/** One laid piece: what it is (0 painted, 1 a filmed flame, 2 filmed smoke), its middle, half its width and height as seen,
	 * its cover, and how brightly the fire under it lights it (Films: 5), 0 to 1. */
	struct Piece
	{
		int Film = 0;
		Vec At;
		double Half = 0.0, Tall = 0.0, Alpha = 0.0, Glow = 0.0;
	};
	std::vector<Piece> Pieces(Battle& Kit, double Now, const Battle::View& Eye)
	{
		std::vector<Piece> Out;
		const int Laid = Kit.Draw(Now, Eye), Each = Kit.PerPuff(), Ring = Kit.Ring();
		const std::vector<Vec>& P = Kit.Points();
		const std::vector<uint8_t>& C = Kit.Colours();
		const std::vector<float>& F = Kit.Films();
		for (int K = 0; K < Laid; ++K)
		{
			const size_t First = static_cast<size_t>(K) * static_cast<size_t>(Each), Tell = static_cast<size_t>(K) * static_cast<size_t>(Battle::FilmTold);
			Piece Is;
			for (size_t I = First; I < First + static_cast<size_t>(Each); ++I)
			{
				Is.Alpha = std::max(Is.Alpha, C[I * 4 + 3] / 255.0);
			}
			if (Is.Alpha <= 0.02)
			{
				continue;
			}
			Is.Film = F.size() > Tell ? static_cast<int>(std::lround(F[Tell])) : 0;
			Is.Glow = Is.Film == 2 ? static_cast<double>(F[Tell + 5]) : 0.0;
			double Left = 1.0e9, Right = -1.0e9, Low = 1.0e9, High = -1.0e9;
			for (int I = 0; I < Ring; ++I)
			{
				const Vec& A = P[First + static_cast<size_t>(Each - Ring + I)];
				Is.At = Is.At + A * (1.0 / Ring);
				Left = std::min(Left, A.Dot(Eye.Right));
				Right = std::max(Right, A.Dot(Eye.Right));
				Low = std::min(Low, A.Dot(Eye.Up));
				High = std::max(High, A.Dot(Eye.Up));
			}
			Is.Half = 0.5 * (Right - Left);
			Is.Tall = 0.5 * (High - Low);
			Out.push_back(Is);
		}
		return Out;
	}

	uint64_t SumOf(const Battle& Kit)
	{
		uint64_t Sum = 1469598103934665603ull;
		auto Fold = [&Sum](const void* From, size_t Bytes)
		{
			const unsigned char* At = static_cast<const unsigned char*>(From);
			for (size_t I = 0; I < Bytes; ++I) { Sum = (Sum ^ At[I]) * 1099511628211ull; }
		};
		for (const Vec& V : Kit.Points()) { const double At[3] = { V.X, V.Y, V.Z }; Fold(At, sizeof(At)); }
		Fold(Kit.Colours().data(), Kit.Colours().size());
		return Sum;
	}

	/** Every frame of a scene as one number: Do is called before each, with its number and its time. */
	uint64_t Film(const FxLamps::JsonRecipe& Recipe, double Seconds, const Battle::View& Eye, const std::function<void(Battle&, int, double)>& Do)
	{
		Battle Kit;
		Begin(Kit, Recipe, Vec(-2.0, 1.0, 0.0));
		Kit.Draw(0.0, Eye);
		uint64_t Sum = 0;
		for (int F = 0; F < static_cast<int>(Seconds * 30.0); ++F)
		{
			Do(Kit, F, F / 30.0);
			Kit.Draw(F / 30.0, Eye);
			Sum = Sum * 31ull + SumOf(Kit);
		}
		return Sum;
	}

	/** What the looks table bursts on ships: its sizes at sea and the sizes its ways name themselves. */
	std::set<std::string> SizesAtSea(const LandJson::Json& Fates)
	{
		std::set<std::string> Out;
		for (const LandJson::Json& One : Fates["sizes"]["sea"].Values) { Out.insert(One.Str()); }
		for (const LandJson::Json& Way : Fates["ways"].Items)
		{
			for (const LandJson::Json& Beat : Way["beats"].Items)
			{
				const std::string Kind = Beat["kind"].Str("");
				if (Way["domain"].Str("") == "sea" && Beat["do"].Str("") == "blast" && !Kind.empty() && Kind[0] != '$') { Out.insert(Kind); }
			}
		}
		return Out;
	}

	constexpr double Deck = 9.0;

	// ---- a hit on her ----
	void Hits(const FxLamps::JsonRecipe& Sea, const LandJson::Json& Fates)
	{
		std::printf("a hit on a ship\n");
		const std::set<std::string> Sizes = SizesAtSea(Fates);
		int Without = 0;
		double Reach = 1.0e9;
		for (const std::string& Size : Sizes)
		{
			const double Across = Sea.Get("sizes." + Size + ".deck.across_m", 0.0);
			Without += Across > 0.0 && Sea.Get("sizes." + Size + ".scale", 0.0) > 0.0 ? 0 : 1;
			Reach = std::min(Reach, Sea.Get("sizes." + Size + ".deck.beyond_m", 0.0));
		}
		Check(Sizes.size() >= 4 && Without == 0, "each size the looks table bursts on a ship has its ball of fire", Say("%.0f sizes", static_cast<double>(Sizes.size())));
		Check(Reach >= 12000.0, "and is seen from as far as a battle is watched", Say("%.0f m", Reach));
		const double Wide[4] = { Sea.Get("sizes.how105.deck.across_m", 0.0), Sea.Get("sizes.how150.deck.across_m", 0.0), Sea.Get("sizes.bomb250.deck.across_m", 0.0), Sea.Get("sizes.bomb500.deck.across_m", 0.0) };
		Check(Wide[0] < Wide[1] && Wide[1] < Wide[2] && Wide[2] < Wide[3], "the bigger the gun, the wider", Say("%.1f, %.1f, %.1f and %.1f m", Wide[0], Wide[1], Wide[2], Wide[3]));

		constexpr double Way = 14.0; // (27 knots)
		constexpr int Seeds = 12;
		for (const std::string& Size : Sizes)
		{
			const double Across = Sea.Get("sizes." + Size + ".deck.across_m", 1.0);
			// (looked at twice: soon, and six seconds on or six tenths of its shortest piece's life, whichever is first: past that it goes, in wisps)
			const int Late = static_cast<int>(30.0 * std::min(6.0, 0.6 * Sea.Get("sizes." + Size + ".deck.smoke_s.0", 0.0)));
			double Middle[2] = { 0.0, 0.0 }, Joined[2] = { 0.0, 0.0 }, Ahead = 0.0, Most = 0.0;
			for (int Seed = 0; Seed < Seeds; ++Seed)
			{
				Battle Kit;
				Begin(Kit, Sea, Vec(), 100 + Seed);
				const Battle::View Eye = Looking(Vec(0.0, 420.0, 40.0), Vec(0.0, 0.0, 15.0));
				Kit.Draw(0.0, Eye);
				Kit.Shell(0.02, Vec(0.0, 0.0, Deck), Size.c_str(), "town", true, Vec(), Vec(Way, 0.0, 0.0));
				for (int F = 1; F <= std::max(75, Late); ++F)
				{
					const double Now = 0.02 + F / 30.0;
					const std::vector<Piece> Laid = Pieces(Kit, Now, Eye);
					Most = std::max(Most, static_cast<double>(Laid.size()));
					const int Which = F == 75 ? 0 : F == Late ? 1 : -1;
					double Sum = 0.0, Along = 0.0;
					std::vector<const Piece*> Smoke;
					for (const Piece& Is : Laid)
					{
						if (Is.Film != 2) { continue; }
						const double Much = Is.Alpha * Is.Half * Is.Tall;
						Sum += Much;
						Along += Much * Is.At.X;
						Smoke.push_back(&Is);
						// (ahead of the place she was hit in, which has gone on: its own half width and the throw of its tongues aside)
						Ahead = std::max(Ahead, Is.At.X - Way * (Now - 0.02) - 1.2 * Across);
					}
					if (Which < 0 || Sum <= 0.0) { continue; }
					Middle[Which] += Along / Sum / Seeds;
					// (what of it hangs together: pieces whose solid middles, six tenths of them, touch)
					std::vector<int> Of(Smoke.size());
					for (size_t I = 0; I < Of.size(); ++I) { Of[I] = static_cast<int>(I); }
					for (size_t Round = 0; Round < Of.size(); ++Round)
					{
						for (size_t I = 0; I < Of.size(); ++I)
						{
							for (size_t J = 0; J < Of.size(); ++J)
							{
								const bool bTouch = std::fabs(Smoke[I]->At.X - Smoke[J]->At.X) < 0.6 * (Smoke[I]->Half + Smoke[J]->Half) && std::fabs(Smoke[I]->At.Z - Smoke[J]->At.Z) < 0.6 * (Smoke[I]->Tall + Smoke[J]->Tall);
								if (bTouch && Of[J] < Of[I]) { Of[I] = Of[J]; }
							}
						}
					}
					std::map<int, double> Parts;
					for (size_t I = 0; I < Of.size(); ++I) { Parts[Of[I]] += Smoke[I]->Alpha * Smoke[I]->Half * Smoke[I]->Tall; }
					double Big = 0.0;
					for (const auto& Part : Parts) { Big = std::max(Big, Part.second); }
					Joined[Which] += Big / Sum / Seeds;
				}
			}
			const double Gone[2] = { Way * 2.5, Way * Late / 30.0 };
			Check(Middle[0] > 0.2 * Gone[0] && Middle[0] < 0.9 * Gone[0] && Middle[1] > 0.12 * Gone[1] && Middle[1] < 0.7 * Gone[1], Size + ": on a ship at 27 knots its smoke hangs between where it burst and where she is",
				Say("after 2.5 s %.0f m of the %.0f she has gone, later %.0f of %.0f", Middle[0], Gone[0], Middle[1], Gone[1]));
			Check(Ahead <= 0.0, Size + ": and never runs ahead of her", Say("%.1f m", Ahead));
			Check(Joined[0] > 0.9 && Joined[1] > 0.8, Size + ": and hangs together", Say("%.0f of a hundred of it in one after 2.5 s, %.0f after %.1f s", 100.0 * Joined[0], 100.0 * Joined[1], Late / 30.0));
			Check(Most <= 80.0, Size + ": a handful of pieces", Say("%.0f", Most));
		}
	}

	// ---- a ship lost to fire that runs on ----
	constexpr double Long = 200.0, Beam = 22.0;
	struct Pose { Vec At, Lies, Goes; };
	/** Fourteen metres a second and losing it, and the helm over all the while: 40 degrees by the time she stops. */
	Pose HerAt(double Now)
	{
		constexpr double V0 = 14.0, Slows = 0.35;
		Pose Out;
		const double Stops = V0 / Slows;
		auto Heads = [&](double T) { return 0.7 * std::min(T, Stops) / Stops; };
		constexpr int Steps = 400;
		for (int I = 0; I < Steps; ++I)
		{
			const double T = std::min(Now, Stops) * (I + 0.5) / Steps, V = V0 - Slows * T;
			Out.At = Out.At + Vec(std::cos(Heads(T)), std::sin(Heads(T)), 0.0) * (V * std::min(Now, Stops) / Steps);
		}
		Out.At.Z = Deck;
		const Vec Ahead(std::cos(Heads(Now)), std::sin(Heads(Now)), 0.0);
		Out.Lies = Ahead * (0.5 * Long);
		Out.Goes = Ahead * std::max(0.0, V0 - Slows * Now);
		return Out;
	}

	void Burns(const FxLamps::JsonRecipe& Sea)
	{
		std::printf("a ship lost to fire that runs on\n");
		const double A = Sea.Get("oil_fires.wall.line.0", 0.0), B = Sea.Get("oil_fires.wall.line.1", 0.0);
		Battle Kit;
		Begin(Kit, Sea, Vec(-2.0, 1.0, 0.0));
		Kit.Draw(0.0, Looking(Vec(0.0, 600.0, 90.0), Vec(0.0, 0.0, 30.0)));
		const Pose First = HerAt(0.0);
		Kit.ShipFire(0.0, 7, First.At, 0.6 * Long, "wall", First.Lies, 0.42 * Beam, 0.0, 0.0, 0.3);
		double OffAlong = 0.0, OffBeside = 0.0, Most = 0.0, Astern = 0.0, Ovals = 0.0, Over = 0.0, Past = 0.0;
		int Bare = 0, Flames = 0, Turned = 0;
		for (int F = 0; F <= 30 * 60; ++F)
		{
			const double Now = F / 30.0;
			const Pose Her = HerAt(Now);
			Kit.ShipFireMove(Now, 7, Her.At, Her.Lies, Her.Goes);
			const Vec Ahead = Her.Lies * (2.0 / Long), Abeam(-Ahead.Y, Ahead.X, 0.0);
			const Battle::View Eye = Looking(Her.At + Abeam * 500.0 + Vec(0.0, 0.0, 80.0), Her.At + Vec(0.0, 0.0, 20.0));
			// (every sixth frame looked at piece by piece: the rest laid, as the game lays them)
			if (F % 6 != 0)
			{
				Kit.Draw(Now, Eye);
				continue;
			}
			int Here = 0;
			double Sum = 0.0, Along = 0.0;
			const std::vector<Piece> Laid = Pieces(Kit, Now, Eye);
			Most = std::max(Most, static_cast<double>(Laid.size()));
			for (const Piece& Is : Laid)
			{
				const Vec Off = Is.At - Her.At;
				if (Is.Film == 1)
				{
					++Here;
					// (its middle: half a flame's lean to the wind and to her way is not a fault)
					OffAlong = std::max({ OffAlong, Off.Dot(Ahead) - B * 0.5 * Long, A * 0.5 * Long - Off.Dot(Ahead) });
					OffBeside = std::max(OffBeside, std::fabs(Off.Dot(Abeam)) - 0.5 * Beam);
				}
				else if (Is.Film == 2)
				{
					Sum += Is.Alpha * Is.Half * Is.Tall;
					Along += Is.Alpha * Is.Half * Is.Tall * Off.Dot(Ahead);
					// (how it glows over her burning deck, and past the end of it, while she still makes six knots or more)
					if (Her.Goes.Length() > 3.0 && Is.Alpha > 0.3)
					{
						const double From = Off.Dot(Ahead) - A * 0.5 * Long;
						Over = From > 20.0 ? std::max(Over, Is.Glow) : Over;
						Past = From < -60.0 ? std::max(Past, Is.Glow) : Past;
					}
				}
			}
			Flames += Here;
			Bare += Now > 0.5 && Here == 0 ? 1 : 0;
			if (F == 30 * 15) { Astern = Along / std::max(Sum, 1.0); }
			Vec OvalA, OvalB;
			if (Kit.OilSlick(7, OvalA, OvalB) && OvalA.Unit(Vec()).Dot(Ahead) > 0.9999) { ++Turned; }
			Ovals += 1.0;
		}
		Check(Flames > 1000 && Bare == 0, "flames on her in every frame, while she runs and once she lies", Say("%.0f of a frame", Flames / Ovals));
		Check(OffAlong < 12.0 && OffBeside < 9.0, "on her deck and nowhere else, as she slows and turns", Say("%.1f m past the ends of the burning deck and %.1f m over her side at most", OffAlong, OffBeside));
		Check(Astern < -0.5 * Long, "her smoke is left astern while she has way on", Say("its middle %.0f m astern of amidships after 15 s", -Astern));
		Check(Over > 0.3 && Past < 0.25 * Over, "it glows over her burning deck and is dark once it is past the end of it", Say("lit %.2f there, %.2f sixty metres astern", Over, Past));
		Check(Turned == static_cast<int>(Ovals), "and what lights the water under her turns with her");

		const Battle::View Eye = Looking(Vec(0.0, 500.0, 80.0), Vec(0.0, 0.0, 30.0));
		const std::function<void(Battle&, int, double)> Lies = [&First](Battle& Of, int F, double)
		{
			if (F == 0) { Of.ShipFire(0.0, 7, First.At, 0.6 * Long, "wall", First.Lies, 0.42 * Beam, 0.0, 0.0, 0.3); }
		};
		const std::function<void(Battle&, int, double)> Told = [&](Battle& Of, int F, double Now)
		{
			Lies(Of, F, Now);
			Of.ShipFireMove(Now, 7, First.At, First.Lies, Vec());
			Of.ShipFireMove(Now, 8, First.At, First.Lies, Vec(9.0, 0.0, 0.0)); // (no such fire)
			const double No = std::sqrt(-1.0);
			Of.ShipFireMove(Now, 7, Vec(No, 0.0, 0.0), First.Lies, Vec());
			Of.ShipFireMove(Now, 7, First.At, Vec(No, 0.0, 0.0), Vec());
		};
		Check(Film(Sea, 12.0, Eye, Lies) == Film(Sea, 12.0, Eye, Told), "told that she lies where she lay, it is the fire it was, to the byte; and another ship's number or no number moves nothing");
	}

	/** A destroyer ablaze from end to end in a wind across her, seen from its side: how much of her smoke's own outline, from
	 * 60 to 700 metres down the wind, is covered by smoke (0 to 1), and the smoke's painted area in square metres. */
	struct Streak
	{
		double Whole = 0.0, Painted = 0.0;
	};
	Streak Streams(const FxLamps::JsonRecipe& Recipe, double Speed)
	{
		Battle Kit;
		Begin(Kit, Recipe, Vec(-Speed, 0.0, 0.0));
		const Battle::View Eye = Looking(Vec(-200.0, 900.0, 40.0), Vec(-200.0, 0.0, 60.0));
		Kit.Draw(0.0, Eye);
		Kit.ShipFire(0.0, 7, Vec(0.0, 0.0, Deck), 0.6 * 110.0, "wall", Vec(0.0, 55.0, 0.0), 4.5, 0.0, 0.0, 0.0);
		constexpr double Cell = 4.0;
		constexpr int Across = 160, Up = 125;
		Streak Out;
		int Looks = 0;
		for (int F = 0; F <= 30 * 125; F += 3)
		{
			const double Now = F / 30.0;
			if (F < 30 * 110 || F % 60 != 0) // (all of it laid: the longest-lived puffs live 110 seconds)
			{
				Kit.Draw(Now, Eye);
				continue;
			}
			std::vector<double> Clear(static_cast<size_t>(Across * Up), 1.0);
			for (const Piece& Is : Pieces(Kit, Now, Eye))
			{
				if (Is.Film != 2) { continue; }
				Out.Painted += 4.0 * Is.Half * Is.Tall;
				// (the smoke fills the middle three quarters of its square)
				const double R = 0.75 * std::min(Is.Half, Is.Tall);
				for (int X = 0; X < Across; ++X)
				{
					for (int Z = 0; Z < Up; ++Z)
					{
						const double Dx = -60.0 - (X + 0.5) * Cell - Is.At.X, Dz = (Z + 0.5) * Cell - Is.At.Z;
						if (Dx * Dx + Dz * Dz < R * R) { Clear[static_cast<size_t>(X * Up + Z)] *= 1.0 - std::min(Is.Alpha, 1.0); }
					}
				}
			}
			double Covered = 0.0, Outline = 0.0;
			// (the outline: from the lowest to the highest smoke within thirty metres to either side)
			for (int X = 0; X < Across; ++X)
			{
				int Low = Up, High = -1;
				for (int Side = std::max(X - 7, 0); Side <= std::min(X + 7, Across - 1); ++Side)
				{
					for (int Z = 0; Z < Up; ++Z)
					{
						if (Clear[static_cast<size_t>(Side * Up + Z)] < 0.5) { Low = std::min(Low, Z); High = std::max(High, Z); }
					}
				}
				for (int Z = Low; Z <= High; ++Z)
				{
					Outline += 1.0;
					Covered += Clear[static_cast<size_t>(X * Up + Z)] < 0.5 ? 1.0 : 0.0;
				}
			}
			Out.Whole += Covered / std::max(Outline, 1.0);
			++Looks;
		}
		Out.Whole /= std::max(Looks, 1);
		Out.Painted /= std::max(Looks, 1);
		return Out;
	}

	/** The owner, 25 December 2026: water from every shell that misses. In the wide shot drawn for it a burning destroyer's
	 * smoke was a string of black balls (wind_widen). */
	void InTheWind(const FxLamps::JsonRecipe& Sea)
	{
		std::printf("her smoke in the wind\n");
		FxLamps::JsonRecipe Before = Sea;
		LandJson::Json None;
		std::string Error;
		LandJson::Parse("{\"oil_fires\": {\"wall\": {\"wind_widen\": 0}}}", None, Error);
		Before.Walk(None, "");
		for (const double Speed : { 7.0, 11.0 })
		{
			const Streak Was = Streams(Before, Speed), Is = Streams(Sea, Speed);
			Check(Is.Whole > 0.8 && Is.Whole > Was.Whole + 0.05, "a burning destroyer's smoke holds together down the wind", Say("%.0f m/s: %.2f of its outline is smoke, %.2f before", Speed, Is.Whole, Was.Whole));
			Check(Is.Painted < 2.0 * Was.Painted, "and paints no more than it must", Say("%.0f square metres of pictures, %.0f before", Is.Painted, Was.Painted));
		}
		const Battle::View Eye = Looking(Vec(0.0, 500.0, 80.0), Vec(0.0, 0.0, 30.0));
		const std::function<void(Battle&, int, double)> Lies = [](Battle& Of, int F, double)
		{
			if (F == 0) { Of.ShipFire(0.0, 7, Vec(0.0, 0.0, Deck), 0.6 * Long, "wall", Vec(0.5 * Long, 0.0, 0.0), 0.42 * Beam, 0.0, 0.0, 0.3); }
		};
		Check(Film(Sea, 12.0, Eye, Lies) == Film(Before, 12.0, Eye, Lies), "in a light air it is the smoke it was, to the byte");
	}

	/** The white water round her as she goes, whole or torn (AAirStage::MoveShip's churns, every so many seconds so many): how
	 * many of the kit's pieces it takes at most, seen from Off metres away. */
	int Boils(const FxLamps::JsonRecipe& Recipe, bool bTorn, double Whole, double Off)
	{
		Battle Kit;
		Begin(Kit, Recipe, Vec(-2.0, 1.0, 0.0));
		const Battle::View Eye = Looking(Vec(0.0, Off, 25.0), Vec(0.0, 0.0, 5.0));
		int Most = 0;
		double Next = 0.0;
		for (int F = 0; F <= 80 * 5; ++F)
		{
			const double T = F / 5.0;
			if (T >= Next && !(bTorn && T >= ShipTorn::Seconds))
			{
				Next = T + (bTorn ? 2.6 : 5.0);
				auto Lay = [&](double From, double To, int Count) { for (int K = 0; K < Count; ++K) { Kit.Shell(T, Vec(From + (To - From) * (K + 0.5) / Count, (K % 2 ? 1.0 : -1.0) * 0.07 * Whole, 0.0), "churn", "water"); } };
				if (!bTorn) { Lay(-0.5 * Whole, 0.5 * Whole, std::clamp(static_cast<int>(std::lround(Whole / 27.5)), 1, 7)); }
				for (int Part = 0; bTorn && Part < 2; ++Part)
				{
					const double Of = (Part ? 0.5 - ShipTorn::Place : 0.5 + ShipTorn::Place) * Whole, Way = Part ? 1.0 : -1.0, Cut = ShipTorn::Place * Whole;
					double From = 0.0, To = 0.0;
					ShipTorn::Awash(ShipTorn::Lies(T, Part == 1, Of, 0.17 * Whole), Of, 0.035 * Whole, 0.03 * Whole, From, To);
					if (From < Of - 0.5) { Lay(Cut + Way * From, Cut + Way * To, std::clamp(static_cast<int>(std::lround((To - From) / 20.0)), 1, 5)); }
				}
			}
			Most = std::max(Most, Kit.Draw(T, Eye));
		}
		return Most;
	}

	// ---- a magazine ----
	void Magazine(const FxLamps::JsonRecipe& Base, const FxLamps::JsonRecipe& Struck, const FxLamps::JsonRecipe& Sea)
	{
		std::printf("a ship whose magazine goes up\n");
		auto Ship = [](double Longer, const Vec& Goes)
		{
			Battle::Hulk Is;
			Is.Bow = Vec(1.0, 0.0, 0.0);
			Is.HalfLong = 0.5 * Longer;
			Is.HalfBeam = 0.06 * Longer;
			Is.Goes = Goes;
			return Is;
		};
		// (what is seen of it at each tenth of a second: its flames' top, its smoke's top, how wide all of it is, how many pieces)
		struct Seen { double Fire = 0.0, Smoke = 0.0, Wide = 0.0, Middle = 0.0; int Count = 0; };
		auto Watch = [&](const FxLamps::JsonRecipe& Recipe, double Longer, const Vec& Goes)
		{
			Battle Kit;
			Begin(Kit, Recipe, Vec(-2.0, 1.0, 0.0));
			const Battle::View Eye = Looking(Vec(0.0, 2200.0, 120.0), Vec(0.0, 0.0, 120.0));
			Kit.Draw(0.0, Eye);
			Kit.Magazine(0.0, Vec(0.25 * Longer, 0.0, 10.0), Ship(Longer, Goes));
			std::vector<Seen> Out;
			for (int F = 0; F <= 150 * 10; ++F)
			{
				const std::vector<Piece> All = Pieces(Kit, F / 10.0, Eye);
				Seen Is;
				double Left = 1.0e9, Right = -1.0e9, Cover = 0.0;
				for (const Piece& One : All)
				{
					if (One.Alpha < 0.15 || One.Film == 0) { continue; }
					double& Reach = One.Film == 2 && One.Glow < 0.35 ? Is.Smoke : Is.Fire; // (its balls are smoke with fire in them)
					Reach = std::max(Reach, One.At.Z + 0.7 * One.Tall);
					Left = std::min(Left, One.At.X - 0.7 * One.Half);
					Right = std::max(Right, One.At.X + 0.7 * One.Half);
					Is.Middle += One.At.X * One.Half * One.Tall * One.Alpha;
					Cover += One.Half * One.Tall * One.Alpha;
				}
				Is.Middle = Cover > 0.0 ? Is.Middle / Cover : 0.0;
				Is.Wide = std::max(0.0, Right - Left);
				Is.Count = static_cast<int>(All.size());
				Out.push_back(Is);
			}
			return Out;
		};
		auto Top = [](const std::vector<Seen>& Of, double Seen::* What) { double M = 0.0; for (const Seen& S : Of) { M = std::max(M, S.*What); } return M; };
		const double Big = 230.0, Small = 105.0;
		const std::vector<Seen> Great = Watch(Sea, Big, Vec()), Little = Watch(Sea, Small, Vec()), Running = Watch(Sea, Big, Vec(9.0, 0.0, 0.0));
		Check(Top(Great, &Seen::Fire) > 0.7 * Big && Top(Little, &Seen::Fire) > 0.7 * Small && Top(Little, &Seen::Fire) < 0.65 * Top(Great, &Seen::Fire), "its fire stands three quarters as high as she is long and more, a destroyer's by her own length",
			Say("%.0f m over a ship of %.0f, %.0f m over one of %.0f", Top(Great, &Seen::Fire), Big, Top(Little, &Seen::Fire), Small));
		Check(Top(Great, &Seen::Smoke) > 1.3 * Big, "its cloud higher", Say("%.0f m, %.0f across", Top(Great, &Seen::Smoke), Top(Great, &Seen::Wide)));
		Check(Great[600].Smoke > Big && Great[600].Count > 5 && Great[1500].Count == 0, "which stands a minute after and is gone in two and a half", Say("%.0f pieces after 60 s, %.0f after 100, %.0f after 150", Great[600].Count, Great[1000].Count, Great[1500].Count));
		Check(Running[30].Middle > Great[30].Middle + 5.0 && Running[30].Middle < Great[30].Middle + 27.0, "from a ship under way it has some of her way on it, and never outruns her", Say("%.0f m on after 3 s of 9 metres a second", Running[30].Middle - Great[30].Middle));
		// (her fire a second after: the widest it is anywhere in its upper third, against the stem under it)
		{
			Battle Kit;
			Begin(Kit, Sea, Vec());
			const Battle::View Eye = Looking(Vec(0.0, 2200.0, 120.0), Vec(0.0, 0.0, 120.0));
			Kit.Draw(0.0, Eye);
			Kit.Magazine(0.0, Vec(0.0, 0.0, 10.0), Ship(Big, Vec()));
			const std::vector<Piece> All = Pieces(Kit, 0.9, Eye);
			double Up = 0.0;
			for (const Piece& One : All) { Up = One.Film == 2 && One.Glow > 0.35 ? std::max(Up, One.At.Z + 0.7 * One.Tall) : Up; }
			const auto Across = [&](double Z)
			{
				double From = 1.0e9, To = -1.0e9;
				for (const Piece& One : All)
				{
					if (One.Film != 2 || One.Glow < 0.35 || One.Alpha < 0.15 || std::fabs(One.At.Z - Z) > 0.7 * One.Tall) { continue; }
					const double Half = 0.7 * One.Half * std::sqrt(1.0 - std::pow((One.At.Z - Z) / (0.7 * One.Tall), 2.0));
					From = std::min(From, One.At.X - Half);
					To = std::max(To, One.At.X + Half);
				}
				return std::max(0.0, To - From);
			};
			double Head = 0.0, Stem = 1.0e9;
			for (double K = 0.66; K < 0.96; K += 0.02) { Head = std::max(Head, Across(K * Up)); }
			for (double K = 0.40; K < 0.66; K += 0.02) { Stem = std::min(Stem, Across(K * Up)); }
			Check(Head > 1.6 * Stem && Stem > 0.0, "and it rolls out into a head over a narrower stem, no chimney", Say("%.0f m across over %.0f, %.0f m up", Head, Stem, Up));
		}
		int Most = 0;
		for (const Seen& S : Great) { Most = std::max(Most, S.Count); }
		Check(Most < 450, "a share of the kit's room", Say("%.0f pieces at most", Most));

		Battle Has, Bare, Off;
		Begin(Has, Sea, Vec());
		Begin(Bare, Base, Vec());
		Begin(Off, Struck, Vec());
		Check(Has.HasMagazine() && !Bare.HasMagazine() && !Off.HasMagazine(), "only where the recipe has one: the air battles' ships go up as they did, and so do the sea's without the row seamagazine");
		const Battle::View Eye = Looking(Vec(0.0, 500.0, 80.0), Vec(0.0, 0.0, 30.0));
		const std::function<void(Battle&, int, double)> Hit = [](Battle& Kit, int F, double Now) { if (F % 25 == 0 && F < 100) { Kit.Shell(Now, Vec(F, 0.0, Deck), "how150", "town", true); } };
		const std::function<void(Battle&, int, double)> Both = [&](Battle& Kit, int F, double Now) { if (F == 10) { Check(!Kit.Magazine(Now, Vec(), Ship(Big, Vec())), "without its rows the kit says that it drew nothing"); } Hit(Kit, F, Now); };
		Check(Film(Base, 6.0, Eye, Hit) == Film(Base, 6.0, Eye, Both), "and every other piece is as it was, to the byte");

		// (the sea along her sides: walls of spray where the columns of water are filmed, never inside her; else its ring)
		auto Water = [&](bool bFilmed)
		{
			Battle Kit;
			Begin(Kit, Sea, Vec(-2.0, 1.0, 0.0));
			Kit.SetFilmWater(bFilmed);
			const Battle::View From = Looking(Vec(0.0, 900.0, 60.0), Vec(0.0, 0.0, 30.0));
			Kit.Draw(0.0, From);
			Kit.Magazine(0.0, Vec(0.25 * Big, 0.0, 10.0), Ship(Big, Vec()));
			return Pieces(Kit, 1.6, From);
		};
		int Walls = 0, Inside = 0, Low = 0;
		double Highest = 0.0;
		for (const Piece& One : Water(true))
		{
			if (One.Film != 5) { Low += One.At.Z < 6.0 && One.Film == 2; continue; }
			++Walls;
			Inside += std::fabs(One.At.Y) < 0.06 * Big;
			Highest = std::max(Highest, One.At.Z + One.Tall);
		}
		int Columns = 0, Ring = 0;
		for (const Piece& One : Water(false)) { Columns += One.Film == 5; Ring += One.At.Z < 6.0 && One.Film == 2; }
		Check(Walls >= 10 && Inside == 0 && Highest > 0.08 * Big && Highest < 0.2 * Big, "the sea goes up along her sides in walls of spray", Say("%.0f of them, %.0f inside her, %.0f m the highest", Walls, Inside, Highest));
		Check(Columns == 0 && Ring >= Low + 12, "and is the low ring it was where the columns are not filmed", Say("%.0f low pieces against %.0f, %.0f columns", Ring, Low, Columns));
		const int Torn = Boils(Sea, true, Big, 400.0), Entire = Boils(Sea, false, Big, 400.0);
		Check(Torn > Entire && Torn < 700, "and the white water round her two halves takes less than a quarter of the kit's room", Say("%.0f pieces at most, %.0f round a whole ship as she sinks", Torn, Entire));
	}

	// ---- smoke that drifts past the camera ----
	void PastTheLens(const FxLamps::JsonRecipe& Sea, const FxLamps::JsonRecipe& Without)
	{
		std::printf("smoke that drifts close past the camera (game.film_smoke_near)\n");
		// (a hole that smokes, and an eye that stands in the way of its smoke, 45 m down the wind)
		struct Told { int Looms = 0, All = 0, Far = 0; double Jump = 0.0; };
		auto Watch = [](const FxLamps::JsonRecipe& Recipe)
		{
			Battle Kit;
			Begin(Kit, Recipe, Vec(0.0, 8.0, 0.0));
			Kit.Wound(0.0, 7, Vec(0.0, 0.0, 9.0), "bomb500");
			const Vec Stands(4.0, 45.0, 14.0);
			const Battle::View Eye = Looking(Stands, Vec(0.0, 0.0, 12.0));
			Told Out;
			for (int I = 1; I <= 30 * 25; ++I)
			{
				const double Now = I / 30.0;
				Kit.WoundMove(Now, 7, Vec(0.0, 0.0, 9.0), Vec());
				for (const Piece& One : Pieces(Kit, Now, Eye))
				{
					const double Off = (One.At - Stands).Length();
					if (One.Film != 2) { continue; }
					Out.Looms += Off < 50.0 && 2.0 * One.Half > 1.15 * Off && One.Alpha > 0.1 ? 1 : 0; // (its card is half as wide again as the smoke on it)
					++Out.All;
				}
				Out.Far += static_cast<int>(Pieces(Kit, Now, Looking(Vec(0.0, 300.0, 14.0), Vec(0.0, 0.0, 12.0))).size());
			}
			return Out;
		};
		const Told New = Watch(Sea), Was = Watch(Without);
		Check(New.Looms == 0 && Was.Looms > 100, "no billow stands as wide as the picture before the lens", Say("%.0f of them in 25 s, %.0f without the row", New.Looms, Was.Looms));
		Check(New.All > 0.2 * Was.All, "and the smoke behind it is there as before", Say("%.0f pieces against %.0f", New.All, Was.All));
		Check(New.Far == Was.Far, "seen from 300 m nothing of it changes", Say("%.0f pieces against %.0f", New.Far, Was.Far));
	}

	// ---- and what is left of her ----
	void TornInTwo()
	{
		std::printf("torn in two by it (ShipTorn)\n");
		const ShipTorn::Part None = ShipTorn::Lies(0.0, true, 60.0, 30.0);
		Check(None.Rise == 0.0 && None.Roll == 0.0 && None.Depth == 0.0, "she lies as she lay until it goes up");
		for (const double Whole : { 230.0, 105.0 })
		{
			const double High = 0.17 * Whole;
			for (const bool bShort : { true, false })
			{
				const double Of = (bShort ? 0.5 - ShipTorn::Place : 0.5 + ShipTorn::Place) * Whole, Gone = bShort ? 28.0 : ShipTorn::Seconds;
				double Turn = 0.0, Drop = 0.0, Peak = 0.0, Steep = 0.0, Under = -1.0, Rises = 1.0e9;
				bool bDown = true;
				ShipTorn::Part Was;
				for (int F = 1; F <= 60 * 60; ++F)
				{
					const double T = F / 60.0;
					const ShipTorn::Part Is = ShipTorn::Lies(T, bShort, Of, High);
					Turn = std::max({ Turn, std::abs(Is.Rise - Was.Rise) * 60.0, std::abs(Is.Roll - Was.Roll) * 60.0 });
					Drop = std::max(Drop, (Is.Depth - Was.Depth) * 60.0);
					bDown = bDown && Is.Depth >= Was.Depth && Is.Rise >= Was.Rise;
					// (her whole end's keel line over the sea, and the highest any of the part can stand)
					const double End = Of * std::sin(Is.Rise * 3.14159265358979 / 180.0) - Is.Depth;
					Peak = std::max(Peak, End);
					Steep = std::max(Steep, Is.Rise);
					if (Is.Rise > 0.5 * (bShort ? 64.0 : 32.0)) { Rises = std::min(Rises, T); }
					if (Under < 0.0 && End + High < 0.0) { Under = T; }
					Was = Is;
				}
				const std::string Which = std::string(bShort ? "the short part" : "the long part") + (Whole > 200.0 ? " of a battleship" : " of a destroyer");
				Check(bDown && Turn < 9.0 && Drop < 14.0, Which + ": no jump in it, and it only goes down", Say("%.1f degrees and %.1f m a second at most", Turn, Drop));
				Check(Peak > 0.2 * Of && Steep > 30.0, Which + ": its whole end stands up out of the sea", Say("%.0f m up, %.0f degrees, half of it after %.0f s", Peak, Steep, Rises));
				Check(Under > 0.6 * Gone && Under <= Gone, Which + ": and it is under", Say("after %.0f s", Under));
				// (where the sea breaks along it: all of it at first, then a stretch that is wet and no longer, ending as it goes under)
				const double Keel = 0.035 * Whole, Board = 0.03 * Whole;
				double From = 0.0, To = 0.0, Widest = 0.0, Dry = -1.0;
				bool bInside = true;
				ShipTorn::Awash(ShipTorn::Lies(0.0, bShort, Of, High), Of, Keel, Board, From, To);
				const bool bAll = From == 0.0 && To == Of;
				for (int F = 1; F <= 50 * 10; ++F)
				{
					const double T = F / 10.0, Up = std::sin(ShipTorn::Lies(T, bShort, Of, High).Rise * 3.14159265358979 / 180.0);
					ShipTorn::Awash(ShipTorn::Lies(T, bShort, Of, High), Of, Keel, Board, From, To);
					bInside = bInside && From >= 0.0 && From <= To && To <= Of;
					if (Up > 0.5) { Widest = std::max(Widest, To - From); }
					if (Dry < 0.0 && From >= Of) { Dry = T; }
				}
				Check(bAll && bInside && Widest < 0.2 * Whole && Dry > 0.5 * Gone && Dry <= Gone, Which + ": the sea boils only where it breaks along it", Say("%.0f m of it at most once it is steep, none after %.0f s", Widest, Dry));
				// (where what burns inside comes out: at the torn end at first, then up along the deck with the sea, never under it)
				// (a deck that still lies nearly level goes under fast, a destroyer's at 30 metres a second: under 40 is no jump)
				double Off = 0.0, Over = 0.0, WasOff = -1.0e9, Hop = 0.0, Shut = -1.0, Highest = 0.0;
				bool bOver = true, bOn = true;
				for (int F = 0; F <= 50 * 10 && Shut < 0.0; ++F)
				{
					const ShipTorn::Part Is = ShipTorn::Lies(F / 10.0, bShort, Of, High);
					if (!ShipTorn::Mouth(Is, Of, Board, Off, Over)) { Shut = F / 10.0; break; }
					const double Turned = Is.Rise * 3.14159265358979 / 180.0, S = Off * std::cos(Turned) + (Over + Is.Depth) * std::sin(Turned), N = (Over + Is.Depth) * std::cos(Turned) - Off * std::sin(Turned);
					bOver = bOver && Over >= 0.0;
					bOn = bOn && S > -0.01 && S < Of && std::fabs(N - Board) < 0.01; // (on her deck, whichever way she lies)
					if (F > 0) { Hop = std::max(Hop, std::fabs(Off - WasOff) * 10.0); }
					WasOff = Off;
					Highest = std::max(Highest, Over);
				}
				Check(bOver && bOn && Hop < 40.0 && Highest <= Board + 0.01 && std::fabs(Shut - Dry) < 0.3, Which + ": its smoke comes out on her deck where that meets the sea, until it is under",
					Say("%.1f m a second along her at most, %.1f m over the sea, shut after %.1f s", Hop, Highest, Shut));
			}
		}
	}

	// ---- as it was, and the worst of it ----
	void AsItWas(const FxLamps::JsonRecipe& Base, const FxLamps::JsonRecipe& Sea)
	{
		std::printf("without a ship under way, as it was; and a salvo\n");
		const Battle::View Eye = Looking(Vec(0.0, 500.0, 80.0), Vec(0.0, 0.0, 30.0));
		auto Strikes = [](const Vec& Goes, bool bTold)
		{
			return std::function<void(Battle&, int, double)>([Goes, bTold](Battle& Kit, int F, double Now)
			{
				const char* const Sizes[4] = { "bomb500", "bomb250", "how150", "how105" };
				if (F % 20 != 0 || F > 100) { return; }
				const Vec At(12.0 * F / 20.0, 0.0, Deck);
				if (bTold) { Kit.Shell(Now, At, Sizes[F / 20 % 4], "town", true, Vec(), Goes); Kit.FuelBall(Now, At, 12.0, Vec(0.0, 0.0, 6.0), Goes); }
				else { Kit.Shell(Now, At, Sizes[F / 20 % 4], "town", true); Kit.FuelBall(Now, At, 12.0, Vec(0.0, 0.0, 6.0)); }
			});
		};
		const uint64_t Still = Film(Sea, 8.0, Eye, Strikes(Vec(), false));
		Check(Still == Film(Sea, 8.0, Eye, Strikes(Vec(), true)), "a ship that lies still: the same to the byte as with nothing told");
		Check(Still != Film(Sea, 8.0, Eye, Strikes(Vec(14.0, 0.0, 0.0), true)), "(one under way: not)");
		Check(Still == Film(Sea, 8.0, Eye, Strikes(Vec(std::sqrt(-1.0), 0.0, 0.0), true)), "a speed that is no number is none");
		Check(Film(Base, 8.0, Eye, Strikes(Vec(), false)) == Film(Base, 8.0, Eye, Strikes(Vec(14.0, 0.0, 0.0), true)), "without the sea's overlay her speed changes nothing");

		// (two ships ablaze, and four that take eight hits each in ten seconds, three times in half a minute: the most of any
		// recorded battle, the escort carriers' off Samar, is nine in ten seconds on the whole field)
		double Most = 0.0, MostBase = 0.0, Room = 0.0;
		int Least = 1 << 30;
		for (const bool bSea : { true, false })
		{
			Battle Kit;
			Begin(Kit, bSea ? Sea : Base, Vec(-2.0, 1.0, 0.0));
			const Battle::View Far = Looking(Vec(0.0, 1500.0, 200.0), Vec(0.0, 0.0, 30.0));
			Kit.Draw(0.0, Far);
			Room = Kit.Room();
			for (int Ship = 0; Ship < 2; ++Ship) { Kit.ShipFire(0.0, 7 + Ship, Vec(-500.0 + 1000.0 * Ship, 0.0, Deck), 0.6 * Long, "wall", Vec(0.5 * Long, 0.0, 0.0), 0.42 * Beam, 0.0, 0.0, 0.3); }
			for (int F = 0; F < 30 * 45; ++F)
			{
				const double Now = F / 30.0;
				const int In = F % 300;
				if (In < 296 && In % 37 == 0 && F < 900)
				{
					for (int Ship = 0; Ship < 4; ++Ship) { Kit.Shell(Now, Vec(-300.0 + 200.0 * Ship + 8.0 * (In / 37.0), 200.0, Deck), Ship % 2 ? "how150" : "bomb500", "town", true, Vec(), Vec(13.0, 0.0, 0.0)); }
				}
				const int Laid = Kit.Draw(Now, Far);
				(bSea ? Most : MostBase) = std::max(bSea ? Most : MostBase, static_cast<double>(Laid));
				if (bSea && F > 150 && F < 900) { Least = std::min(Least, Laid); }
			}
		}
		Check(Most < 0.95 * Room && Least > 50, "two ships ablaze and ninety-six hits in half a minute stay in the kit's room", Say("%.0f pieces of %.0f at most (%.0f with a tank shell's sparks), never under %.0f", Most, Room, MostBase, static_cast<double>(Least)));
	}

	// ---- the scene's side ----
	void Scene(const std::string& Root)
	{
		std::printf("the scene (its source)\n");
		const std::string Src = Root + "/Source/TheaterCommand/", Open = ReadAll(Src + "Battle/SeaBattle.cpp"), Stage = ReadAll(Src + "Battle/AirStage.cpp"), Looks = ReadAll(Src + "Battle/ShipLooks.cpp"), Kit = ReadAll(Src + "Effects/BattleEffects.cpp"), Rows = ReadAll(Src + "Release2Ship.cpp");
		auto Has = [](const std::string& In, const std::string& What) { return In.find(What) != std::string::npos; };
		const size_t Laid = Open.find("Effects->LayOver(TEXT(\"battle-fx-sea-struck.json\"))"), Begun = Open.find("if (!Effects->Begin(Root, UnitsPerMetre, [this](const FVector& Point)");
		Check(Laid != std::string::npos && Begun != std::string::npos && Laid < Begun && Has(Open, "\tif (bStruck)\n\t{\n\t\tEffects->LayOver(TEXT(\"battle-fx-sea-struck.json\"));"), "the overlay is laid under its own switch, before the kit begins");
		Check(Has(Open, "TakeOnOffWhere(SeaLook, \"TheaterSeaStruck=\", bFilmedFires, &bRefused)") && Has(Open, "bStruck = bStruck && bFilmedFires && Effects;"), "the switch counts only with the filmed fires");
		const size_t Made = Open.find("Stage = Here->SpawnActor<AAirStage>"), Asked = Open.find("Stage->SetWholeFires(bStruck, bStruck);"), Raised = Open.find("Stage->RaiseSea(");
		Check(Made != std::string::npos && Made < Asked && Asked < Raised, "the stage is told once it is there, before its ships are");
		Check(Has(Looks, "bAbove || Lie.bSteel, FVector::ZeroVector, Lie.Goes)"), "a hit is one on her steel, and has her speed");
		Check(Has(Stage, "Lie.Goes = Ship.Goes;") && Has(Stage, "Effects->ShipFireMove(238000 + Ship.Given.Id,"), "her fire goes with her");
		Check(Has(Kit, "Core.ShipFireMove(Time(), Id,") && Has(Kit, "ToFx(Goes)"), "and the kit is told");
		Check(Has(Rows, "TEXT(\"-TheaterSeaStruck=1\")"), "it stands on the release 2 list");
		Check(Has(Rows, "TEXT(\"-TheaterSeaMagazine=1\")") && Has(Open, "TakeOnOffWhere(SeaLook, \"TheaterSeaMagazine=\", bStruck, &bRefused)") && Has(Open, "\t\tif (bMagazine)\n\t\t{\n\t\t\tEffects->LayOver(TEXT(\"battle-fx-sea-magazine.json\"));"), "and a magazine that goes up has a switch of its own, that counts only with this one");
		Check(Has(Stage, "const int32 Blasts = bWholeBlast ? 0 : bBig ? 7 : 3;") && Has(Stage, "Effects->HasMagazine() && !Ship->bHarbour && !Ship->bDocked") && Has(Stage, "ShipTorn::Lies(T, ") && Has(Stage, "ShipTorn::Awash(ShipTorn::Lies(T, "), "a magazine is drawn whole and tears her in two at sea, and only where the kit has one");
		Check(Has(Open, "Kit->HasHullSmoke() && Stage->TornMouth(Pair.Key, Now, Inside)") && Has(Open, "Kit->HullSmokeMove(Id, Inside, FVector::UpVector, Way);") && Has(Open, "if (Age < 40.0 && !B.bOpen)") && Has(Stage, "ShipTorn::Mouth(ShipTorn::Lies(T, false, Long, Ship->High), Long, 0.25 * Ship->Beam, Off, Over)"),
			"and the filmed smoke pours out of her longer part until it is under, in place of the funnel's haze");
	}

	/** How much of the sky the filmed smoke hides: every piece's own size by its cover. */
	double Hides(const std::vector<Piece>& Of)
	{
		double All = 0.0;
		for (const Piece& Is : Of)
		{
			All += Is.Film == 2 ? Is.Half * Is.Tall * Is.Alpha : 0.0;
		}
		return All;
	}

	void SmokesOn(const FxLamps::JsonRecipe& Base, const FxLamps::JsonRecipe& Sea)
	{
		std::printf("a hole that smokes on (the wound rows)\n");
		const Vec Goes(13.0, 0.0, 0.0), Wind(0.0, 8.0, 0.0);
		for (const char* Size : { "bomb500", "bomb250", "how150", "how105", "torpedo" })
		{
			Battle Kit;
			Begin(Kit, Sea, Wind);
			const double For = Kit.WoundFor(Size);
			Check(For > 15.0 && For < 90.0, Say("a hole smokes for %.0f s at most", For), Size);
			const bool bBurst = std::string(Size) != "torpedo";
			auto Hole = [&](double Now) { return Vec(0.0, 0.0, 9.0) + Goes * Now; };
			if (bBurst)
			{
				Kit.Shell(0.0, Hole(0.0), Size, "town", true, Vec(), Goes);
			}
			Check(Kit.Wound(0.0, 7, Hole(0.0), Size), "  its row is read", Size);
			double Most = 0.0, Was = 0.0, Drop = 0.0, DropAt = 0.0, Farthest = 0.0, Last = 0.0, Gone = 0.0;
			int Pieces_ = 0;
			for (int I = 1; I < 30 * 120; ++I)
			{
				const double Now = I / 30.0;
				Kit.WoundMove(Now, 7, Hole(Now), Goes);
				if (I % 6)
				{
					Kit.Draw(Now, Looking(Hole(Now) + Vec(-60.0, -500.0, 20.0), Hole(Now) + Vec(-60.0, 0.0, 20.0)));
					continue;
				}
				const std::vector<Piece> Seen = Pieces(Kit, Now, Looking(Hole(Now) + Vec(-60.0, -500.0, 20.0), Hole(Now) + Vec(-60.0, 0.0, 20.0)));
				const double Hidden = Hides(Seen);
				Most = std::max(Most, Hidden);
				if (Now > 3.0 && Was - Hidden > Drop)
				{
					Drop = Was - Hidden;
					DropAt = Now;
				}
				Was = Hidden;
				Pieces_ = std::max(Pieces_, static_cast<int>(Seen.size()));
				double Nearest = 1.0e9;
				for (const Piece& Is : Seen)
				{
					Nearest = std::min(Nearest, Is.Film == 2 ? (Is.At - Hole(Now)).Length() - std::min(Is.Half, Is.Tall) : 1.0e9);
				}
				if (Now < 0.6 * For)
				{
					Farthest = std::max(Farthest, Nearest);
				}
				if (Hidden > 0.0)
				{
					Last = Now;
				}
				else if (Gone <= 0.0)
				{
					Gone = Now;
				}
			}
			Check(Farthest < 3.0, "  there is always smoke at the hole itself while it burns", Say("%.1f m off it at most", Farthest));
			Check(Drop < 0.035 * Most, "  what is seen of it never goes out at once", Say("at most %.1f%% of it in a fifth of a second, at %.0f s", 100.0 * Drop / Most, DropAt));
			Check(Last > 0.6 * For && Last < For + 45.0 && Gone > 0.0, "  and then there is none left", Say("the last of it %.0f s after the hit", Last));
			Check(Pieces_ < 190, "  few enough pieces", Say("%.0f", Pieces_));
		}

		// (told to stop: no puff after that, and those in the air go on)
		{
			Battle Kit;
			Begin(Kit, Sea, Wind);
			Kit.Wound(0.0, 7, Vec(0.0, 0.0, 9.0), "bomb500");
			const Battle::View Eye = Looking(Vec(-60.0, -500.0, 20.0), Vec(-60.0, 0.0, 20.0));
			for (int I = 1; I <= 300; ++I)
			{
				Kit.WoundMove(I / 30.0, 7, Vec(0.0, 0.0, 9.0), Vec());
				Kit.Draw(I / 30.0, Eye);
			}
			const size_t There = Pieces(Kit, 10.0, Eye).size();
			Kit.WoundOut(7);
			Kit.WoundMove(11.0, 7, Vec(0.0, 0.0, 9.0), Vec());
			const size_t After = Pieces(Kit, 11.0, Eye).size();
			Check(There > 12 && After <= There && After > There / 2, "a hole the sea has reached smokes no more, and its smoke stays in the air", Say("%.0f pieces, then %.0f", static_cast<double>(There), static_cast<double>(After)));
			Check(!Kit.Wound(12.0, 8, Vec(std::nan(""), 0.0, 0.0), "bomb500") && !Kit.Wound(std::nan(""), 8, Vec(), "bomb500") && !Kit.Wound(12.0, 8, Vec(), "no such") && !Kit.Wound(12.0, 8, Vec(), nullptr), "no number, no place and no such size: nothing");
			int Lit = 0;
			for (int I = 0; I < 40; ++I)
			{
				Lit += Kit.Wound(12.0, 100 + I, Vec(), "how105") ? 1 : 0;
			}
			Check(Lit == 16, "never more than sixteen holes at once", Say("%.0f", Lit));
		}
		{
			Battle Kit;
			Begin(Kit, Base, Wind);
			Check(!Kit.Wound(0.0, 7, Vec(), "bomb500") && Kit.WoundFor("bomb500") <= 0.0, "a recipe without the rows (the land and the air battles') has none");
		}
	}
}

int main(int Argc, char** Argv)
{
	const std::string Root = Argc > 1 ? Argv[1] : ".", Effects = Root + "/Content/Effects/";
	LandJson::Json Whole, Over, Great, Fates;
	if (!Read(Effects + "battle-fx.json", Whole) || !Read(Effects + "battle-fx-sea-struck.json", Over) || !Read(Effects + "battle-fx-sea-magazine.json", Great) || !Read(Root + "/Content/Data/Battle/fates.json", Fates))
	{
		return 1;
	}
	FxLamps::JsonRecipe Base, Sea;
	Base.Walk(Whole, "");
	Sea.Walk(Whole, "");
	Sea.Walk(Over, "");
	const FxLamps::JsonRecipe Struck = Sea; // (without the row seamagazine)
	Sea.Walk(Great, "");
	Hits(Sea, Fates);
	Burns(Sea);
	InTheWind(Sea);
	SmokesOn(Base, Sea);
	Magazine(Base, Struck, Sea);
	{
		// (the same recipe with that one row under a name nobody reads)
		std::string Text = ReadAll(Effects + "battle-fx-sea-struck.json"), Error;
		const size_t At = Text.find("\"film_smoke_near\"");
		LandJson::Json Plain;
		FxLamps::JsonRecipe Without;
		Without.Walk(Whole, "");
		if (At != std::string::npos && LandJson::Parse(Text.replace(At, 17, "\"film_smoke_none\""), Plain, Error)) { Without.Walk(Plain, ""); }
		PastTheLens(Sea, Without);
	}
	TornInTwo();
	AsItWas(Base, Sea);
	Scene(Root);
	std::printf("%s: what a hit on a ship shows in a sea battle (%d failed)\n", Failed ? "FAIL" : "pass", Failed);
	return Failed ? 1 : 0;
}
