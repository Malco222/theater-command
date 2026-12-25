// Smoke out of a ship's own openings (Effects/TheaterFxCore's HullSmoke and ShipFireShut, Battle/ShipFireMouths; the owner, 25
// December 2026, of a struck carrier: "Shouldn't smoke be coming out of the windows? It's not just coming out a random side of
// the ship"; AIR-SCENE.md item 177), on the kit's own code, no engine. Run by run.sh.
//
//   1. Without the recipe's row, or without the filmed smoke, nothing smokes; and with the row there and nobody asking, a
//      burning ship and her bursts are laid as without it, to the byte.
//   2. Every opening in a side of the ships given: each puff starts in its opening and never goes in through her plates, comes
//      out past what stands over it before it climbs above it, at no more speed than smoke has, in still air and in a wind that
//      blows on to that side; and when its time is over nothing is left.
//   3. A fire that has a carrier from end to end: her own openings, as the fire reaches them, and with them no flame on her
//      side anywhere else.
//   4. How many pieces it lays.

#define private public // (the test reads the kit's pieces)
#include "../fx_lamps/fx_lamps_recipe.h"
#undef private

#include "Battle/ShipFireMouths.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Bit;
	using TheaterFx::Vec;

	int Checks = 0, Failed = 0;

	void Check(bool bOk, const char* What, const std::string& Got)
	{
		++Checks;
		Failed += bOk ? 0 : 1;
		std::printf("  %s %-100s %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}

	std::string Fmt(const char* F, double A = 0.0, double B = 0.0, double C = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C);
		return Buf;
	}

	std::string TextOf(const std::string& Path)
	{
		std::ifstream In(Path);
		std::stringstream All;
		All << In.rdbuf();
		return All.str();
	}

	std::string Content;

	/** The kit over the sea with the recipes an air battle's ships have. */
	struct Scene
	{
		FxLamps::JsonRecipe Recipe;
		Battle Kit;

		explicit Scene(bool bRow, bool bFilm = true, const Vec& Wind = Vec())
		{
			std::vector<std::string> Files = { "battle-fx.json", "battle-fx-air-struck.json" };
			if (bRow)
			{
				Files.push_back("battle-fx-hullsmoke.json");
			}
			for (const std::string& File : Files)
			{
				LandJson::Json Parsed;
				std::string Error;
				if (!LandJson::Parse(TextOf(Content + "Effects/" + File), Parsed, Error))
				{
					std::printf("%s: %s\n", File.c_str(), Error.c_str());
					std::exit(2);
				}
				Recipe.Walk(Parsed, "");
			}
			Kit.Setup(&Recipe, [](void*, double, double) { return 0.0; }, nullptr, 23);
			Kit.SetSrgbBytes(true);
			Kit.SetWind(Wind);
			Kit.SetFilm(bFilm, bFilm);
		}
	};

	Battle::View Eye()
	{
		Battle::View V;
		V.Eye = Vec(0.0, -320.0, 24.0);
		V.Forward = Vec(0.0, 1.0, 0.0);
		V.Right = Vec(1.0, 0.0, 0.0);
		V.Up = Vec(0.0, 0.0, 1.0);
		V.HalfAcross = 0.6;
		V.HalfUp = 0.34;
		V.PixelsPerRadian = 1600.0;
		V.Sun = Vec(0.4, -0.5, 0.5).Unit();
		return V;
	}

	uint64_t SumOf(const Battle& Kit, int Pieces)
	{
		uint64_t Sum = 1469598103934665603ull;
		const auto Add = [&Sum](const void* What, size_t Bytes)
		{
			const unsigned char* B = static_cast<const unsigned char*>(What);
			for (size_t I = 0; I < Bytes; ++I)
			{
				Sum = (Sum ^ B[I]) * 1099511628211ull;
			}
		};
		const size_t Points = static_cast<size_t>(Pieces) * static_cast<size_t>(Kit.PerPuff());
		Add(Kit.Points().data(), Points * sizeof(Kit.Points()[0]));
		Add(Kit.Colours().data(), Points * 4 * sizeof(Kit.Colours()[0]));
		return Sum;
	}

	/** (1.) A ship that is struck and burns, 20 seconds at 30 frames a second: the sum of all that was drawn. */
	uint64_t Burning(Scene& In, bool bAsk, bool& bOutAny)
	{
		uint64_t Sum = 0;
		bOutAny = false;
		In.Kit.Shell(0.0, Vec(20.0, 0.0, 20.0), "bomb500", "town", true);
		In.Kit.ShipFire(1.0, 9, Vec(0.0, 0.0, 20.0), 150.0, "wall", Vec(125.0, 0.0, 0.0), 13.0, 1.0e6, 0.0);
		if (bAsk)
		{
			Battle::HullMouth Mouth;
			Mouth.At = Vec(0.0, -14.0, 12.0);
			Mouth.Way = Vec(0.0, -1.0, 0.0);
			bOutAny = In.Kit.HullSmoke(1.0, 77, Mouth);
		}
		for (int F = 0; F < 600; ++F)
		{
			const double Now = F / 30.0;
			if (bAsk)
			{
				In.Kit.HullSmokeMove(Now, 77, Vec(0.0, -14.0, 12.0), Vec(0.0, -1.0, 0.0), Vec());
			}
			Sum = Sum * 31 + SumOf(In.Kit, In.Kit.Draw(Now, Eye()));
		}
		return Sum;
	}

	struct Worst
	{
		double Starts = 0.0, Inside = 0.0, Through = 0.0, Fast = 0.0;
		size_t Most = 0, Left = 0;
		int Puffs = 0, Openings = 0;
	};

	/** (2.) One opening in a side by itself, and each of its puffs followed for its whole life. */
	void Follow(const ShipOpenings::Opening& One, const Vec& Wind, Worst& Out)
	{
		Scene In(true, true, Wind);
		Battle::HullMouth Mouth;
		Mouth.At = Vec(One.X, One.Y, One.Z);
		Mouth.Way = Vec(One.WayX, One.WayY, One.WayZ);
		Mouth.Wide = One.Wide;
		Mouth.High = One.High;
		Mouth.Seconds = 12.0;
		Mouth.Over = One.Over;
		Mouth.Out = One.Out;
		In.Kit.HullSmoke(0.0, 5, Mouth);
		const Vec Way = Mouth.Way;
		std::vector<Bit> All;
		size_t Had = 0;
		for (int F = 0; F <= 45 * 10; ++F)
		{
			const double Now = 0.1 * F;
			In.Kit.HullSmokeMove(Now, 5, Mouth.At, Mouth.Way, Vec());
			for (size_t I = Had; I < In.Kit.Bits.size(); ++I)
			{
				All.push_back(In.Kit.Bits[I]);
			}
			In.Kit.Draw(Now, Eye());
			Had = In.Kit.Bits.size();
			Out.Most = std::max(Out.Most, Had);
		}
		Out.Left = std::max(Out.Left, Had);
		++Out.Openings;
		for (const Bit& B : All)
		{
			if (B.Film != 2)
			{
				continue;
			}
			++Out.Puffs;
			const Vec From = B.From - Mouth.At;
			const double Beside = std::fabs(From.Dot(Vec(-Way.Y, Way.X, 0.0)));
			Out.Starts = std::max({ Out.Starts, Beside - 0.5 * One.Wide, std::fabs(From.Z) - 0.5 * One.High, std::fabs(From.Dot(Way)) - 1.0 });
			Vec Was = B.From;
			bool bOver = false;
			for (double Age = 0.1; Age < B.Life; Age += 0.1)
			{
				const Vec At = In.Kit.WhereOwn(B, Age), Off = At - Mouth.At;
				const double Free = Off.Dot(Way);
				Out.Fast = std::max(Out.Fast, (At - Was).Length() / 0.1);
				Was = At;
				if (Off.Z < One.Over)
				{
					Out.Inside = std::max(Out.Inside, -Free);
				}
				else if (!bOver && One.Out > 0.0)
				{
					Out.Through = std::max(Out.Through, One.Out - Free); // (its middle still under the deck as it comes to its height)
				}
				bOver = bOver || Off.Z >= One.Over;
			}
		}
	}
}

int main(int Count, char** Args)
{
	if (Count < 2)
	{
		std::printf("usage: hull_smoke_test <Content folder>\n");
		return 2;
	}
	Content = std::string(Args[1]) + "/";
	std::printf("1. off, and asked by nobody\n");
	{
		bool bAny = false, bNone = false;
		Scene Without(false), With(true), Asked(true), NoFilm(true, false), Before(false), AskedWithout(false);
		Check(!Without.Kit.HasHullSmoke() && With.Kit.HasHullSmoke() && !NoFilm.Kit.HasHullSmoke(), "the row and the filmed smoke, both: else a ship's openings do not smoke", "");
		const uint64_t Plain = Burning(Without, false, bNone), Row = Burning(With, false, bNone), Smokes = Burning(Asked, true, bAny);
		Check(Plain == Row, "with the row there and nobody asking, a burning ship is laid as before, to the byte", "");
		Check(bAny && Smokes != Row, "asked, it smokes", "");
		const uint64_t Refused = Burning(AskedWithout, true, bAny);
		Check(!bAny && Refused == Plain, "asked without the row: refused, and laid as before, to the byte", "");
	}

	ShipOpenings::Table All;
	std::string Error;
	if (!All.Read(TextOf(Content + "Data/Battle/ship-openings.json"), Error))
	{
		std::printf("ship-openings.json: %s\n", Error.c_str());
		return 2;
	}
	std::printf("2. each puff on its way\n");
	for (const char* Ship : { "Akagi", "Yorktown", "Battleship_GER", "Destroyer_USA" })
	{
		const std::vector<ShipOpenings::Opening>* Hers = All.Of(Ship);
		if (!Hers)
		{
			Check(false, "a ship of the table", Ship);
			continue;
		}
		Worst Still, Blown;
		const size_t Step = std::max<size_t>(1, Hers->size() / 40);
		for (size_t K = 0; K < Hers->size(); K += Step)
		{
			const ShipOpenings::Opening& One = (*Hers)[K];
			if (One.WayZ > 0.7)
			{
				continue;
			}
			Follow(One, Vec(), Still);
			Follow(One, Vec(-One.WayX, -One.WayY, 0.0) * 8.0, Blown);
		}
		const std::string Of = std::string(Ship) + Fmt(": %.0f openings, %.0f puffs", Still.Openings, Still.Puffs);
		Check(Still.Puffs > 20 * Still.Openings / 2 && std::max(Still.Starts, Blown.Starts) <= 0.3, "every puff starts in its opening", Of + Fmt(", %.2f m off", std::max(Still.Starts, Blown.Starts)));
		Check(std::max(Still.Inside, Blown.Inside) <= 0.05, "none goes in through her plates, a wind of 8 m/s on that side or none", Fmt("%.2f and %.2f m", Blown.Inside, Still.Inside));
		Check(std::max(Still.Through, Blown.Through) <= 1.5, "and past what stands out over it, before it climbs over that", Fmt("%.1f and %.1f m short", Blown.Through, Still.Through));
		Check(Still.Fast <= 13.0, "at a pace smoke has", Fmt("at most %.1f m/s", Still.Fast));
		Check(Still.Left == 0 && Blown.Left == 0, "and when it is over nothing hangs", Fmt("%.0f left", static_cast<double>(Still.Left)));
		std::printf("       at most %zu pieces out of one opening\n", std::max(Still.Most, Blown.Most));
	}

	std::printf("3. a carrier that burns from end to end\n");
	for (const char* Ship : { "Akagi", "Kaga", "Hiryu", "Soryu", "Yorktown", "Essex" })
	{
		const std::vector<ShipOpenings::Opening>* Hers = All.Of(Ship);
		if (!Hers)
		{
			std::printf("       (%s is not in the table)\n", Ship);
			continue;
		}
		double Half = 0.0;
		for (const ShipOpenings::Opening& One : *Hers)
		{
			Half = std::max(Half, std::fabs(One.X) + 4.0);
		}
		const double From = 0.1;
		const std::vector<ShipOpenings::Opening> Lit = ShipFireMouths::Of(All, Ship, Half, 0.1, From, false, 7);
		bool bGood = Lit.size() >= 8 && static_cast<int>(Lit.size()) <= ShipFireMouths::Most;
		int Port = 0, Starboard = 0;
		double Soonest = 1.0e9, Latest = 0.0;
		for (const ShipOpenings::Opening& One : Lit)
		{
			const double Lies = -One.X / Half - 0.1;
			bGood = bGood && One.WayZ <= 0.7 && Lies >= ShipFireRun::Stern - 1.0e-9 && Lies <= ShipFireRun::Bow + 1.0e-9;
			(One.WayY > 0.5 ? Port : One.WayY < -0.5 ? Starboard : Port) += 1;
			Soonest = std::min(Soonest, One.After);
			Latest = std::max(Latest, One.After);
		}
		Check(bGood && Port >= 3 && Starboard >= 3, "openings of both her sides, all where she burns", std::string(Ship) + Fmt(": %.0f, %.0f and %.0f", static_cast<double>(Lit.size()), Port, Starboard));
		Check(Soonest >= 0.8 && Latest <= 0.8 + ShipFireRun::Seconds && Latest > Soonest + 0.5, "each when the fire has come to it", Fmt("from %.1f to %.1f s", Soonest, Latest));
	}
	{
		const auto Lowest = [](bool bShut)
		{
			Scene In(true);
			In.Kit.ShipFire(0.0, 9, Vec(0.0, 0.0, 20.0), 150.0, "wall", Vec(125.0, 0.0, 0.0), 13.0, 1.0e6, 0.0);
			if (bShut)
			{
				In.Kit.ShipFireShut(9);
			}
			int Below = 0;
			for (int F = 0; F < 900; ++F)
			{
				const int Pieces = In.Kit.Draw(F / 30.0, Eye()), Each = In.Kit.PerPuff();
				for (int I = 0; I < Pieces; ++I)
				{
					double Foot = 1.0e9;
					for (int K = 0; K < Each; ++K)
					{
						Foot = std::min(Foot, In.Kit.Points()[static_cast<size_t>(I * Each + K)].Z);
					}
					Below = std::max(Below, In.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)] == 1.0f && Foot < 15.0 ? 1 : 0);
				}
			}
			return Below;
		};
		const int Open = Lowest(false), Shut = Lowest(true);
		Check(Open == 1 && Shut == 0, "ShipFireShut: her deck's fire has no flames on her side at places of its own", Fmt("%.0f and %.0f", Open, Shut));
	}

	std::printf("4. what it costs\n");
	{
		double Half = 130.0;
		const std::vector<ShipOpenings::Opening> Lit = ShipFireMouths::Of(All, "Akagi", Half, 0.1, 0.1, false, 7);
		size_t Alone = 0, Most = 0;
		for (int With = 0; With < 2; ++With)
		{
			Scene In(true, true, Vec(2.0, 3.0, 0.0));
			In.Kit.ShipFire(0.0, 9, Vec(0.0, 0.0, 20.0), 150.0, "wall", Vec(125.0, 0.0, 0.0), 13.0, 1.0e6, 0.0);
			int Id = 20;
			std::vector<Battle::HullMouth> Mouths;
			for (const ShipOpenings::Opening& One : Lit)
			{
				Battle::HullMouth Mouth;
				Mouth.At = Vec(-One.X, -One.Y, One.Z);
				Mouth.Way = Vec(-One.WayX, -One.WayY, One.WayZ);
				Mouth.Wide = One.Wide;
				Mouth.High = One.High;
				Mouth.Share = One.Share;
				Mouth.After = One.After;
				Mouth.Seconds = 1800.0;
				Mouth.Over = One.Over;
				Mouth.Out = One.Out;
				if (With == 1)
				{
					In.Kit.HullSmoke(0.0, Id++, Mouth);
					Mouths.push_back(Mouth);
				}
			}
			for (int F = 0; F < 60 * 15; ++F)
			{
				const double Now = F / 15.0;
				for (size_t K = 0; K < Mouths.size(); ++K)
				{
					In.Kit.HullSmokeMove(Now, 20 + static_cast<int>(K), Mouths[K].At, Mouths[K].Way, Vec());
				}
				In.Kit.Draw(Now, Eye());
				(With == 1 ? Most : Alone) = std::max(With == 1 ? Most : Alone, In.Kit.Bits.size());
			}
		}
		Check(Most < 2000, "a carrier ablaze and all her openings, seen from 320 m: room left in the kit's 3,000", Fmt("%.0f pieces, %.0f of them without her openings", static_cast<double>(Most), static_cast<double>(Alone)));
	}
	{
		// (a ship torn open, ASeaBattle's Breaks: an opening of half her beam, that climbs faster than a room's window)
		double Top[2] = {}, Thick[2] = {};
		size_t Most = 0, Left = 0;
		for (int Fast = 0; Fast < 2; ++Fast)
		{
			Scene In(true, true, Vec(2.0, 3.0, 0.0));
			Battle::HullMouth Mouth;
			Mouth.At = Vec(0.0, 0.0, 6.0);
			Mouth.Wide = 17.6;
			Mouth.High = 11.2;
			Mouth.Seconds = 61.6;
			Mouth.Climbs = Fast ? 1.8 : 1.0;
			In.Kit.HullSmoke(0.0, 5, Mouth);
			for (int F = 0; F < 80 * 10; ++F)
			{
				const double Now = F / 10.0;
				if (Now < 44.0) { In.Kit.HullSmokeMove(Now, 5, Mouth.At, Mouth.Way, Vec()); }
				if (F == 440) { In.Kit.HullSmokeOut(5); }
				In.Kit.Draw(Now, Eye());
				Left = In.Kit.Bits.size();
				Most = std::max(Most, Left);
				if (F != 200) { continue; }
				for (const Bit& B : In.Kit.Bits)
				{
					if (B.Film != 2) { continue; }
					Top[Fast] = std::max(Top[Fast], In.Kit.WhereOwn(B, Now - B.Born).Z);
					Thick[Fast] += 1.0;
				}
			}
		}
		Check(Top[1] > 1.5 * Top[0] && Top[1] < 200.0, "a ship torn open: told to climb faster, her smoke stands the higher", Fmt("%.0f m after 20 s, %.0f as a window's would", Top[1], Top[0]));
		Check(Most < 160 && Thick[1] > 20.0 && Left == 0, "a share of the kit's room, and all of it gone half a minute after she is", Fmt("%.0f pieces at most, %.0f of smoke after 20 s", static_cast<double>(Most), Thick[1]));
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
