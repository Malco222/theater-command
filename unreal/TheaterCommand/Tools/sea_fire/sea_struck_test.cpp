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
//   - three times the hits of the worst recorded battle, while two ships burn, stay within what the kit has room for;
//   - and that the scene lays and calls all this (--source).
//
//     Tools/sea_fire/run.sh [out folder]
//     sea_struck_test <the project's folder>
#include "../fx_lamps/fx_lamps_recipe.h"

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
	}
}

int main(int Argc, char** Argv)
{
	const std::string Root = Argc > 1 ? Argv[1] : ".", Effects = Root + "/Content/Effects/";
	LandJson::Json Whole, Over, Fates;
	if (!Read(Effects + "battle-fx.json", Whole) || !Read(Effects + "battle-fx-sea-struck.json", Over) || !Read(Root + "/Content/Data/Battle/fates.json", Fates))
	{
		return 1;
	}
	FxLamps::JsonRecipe Base, Sea;
	Base.Walk(Whole, "");
	Sea.Walk(Whole, "");
	Sea.Walk(Over, "");
	Hits(Sea, Fates);
	Burns(Sea);
	AsItWas(Base, Sea);
	Scene(Root);
	std::printf("%s: what a hit on a ship shows in a sea battle (%d failed)\n", Failed ? "FAIL" : "pass", Failed);
	return Failed ? 1 : 0;
}
