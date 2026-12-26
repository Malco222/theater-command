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

	std::printf("5. in a thick fight, and by night\n");
	{
		// (2,700 of the kit's 3,000 pieces are someone else's: her puffs come rarer then, and are the wider for it. They stood apart
		// as separate balls behind a ship under way until 26 December 2026)
		size_t Puffs[2] = {};
		double Widest[2] = {}; // (metres)
		for (int Thick = 0; Thick < 2; ++Thick)
		{
			Scene In(true);
			for (int K = 0; K < (Thick ? 2700 : 0); ++K)
			{
				Bit Other;
				Other.Life = 1.0e6;
				Other.From = Vec(0.0, 9000.0 + K, 5.0);
				Other.R0 = Other.R1 = 0.1;
				In.Kit.Bits.push_back(Other);
			}
			const Vec Goes(12.0, 0.0, 0.0);
			Battle::HullMouth Mouth;
			Mouth.At = Vec(-120.0, 0.0, 14.0);
			Mouth.Way = Vec(0.0, 0.0, 1.0);
			Mouth.Wide = 2.6;
			Mouth.High = 2.0;
			Mouth.Seconds = 60.0;
			In.Kit.HullSmoke(0.0, 5, Mouth);
			int Pieces = 0;
			for (int F = 0; F <= 200; ++F)
			{
				In.Kit.HullSmokeMove(F / 20.0, 5, Mouth.At + Goes * (F / 20.0), Mouth.Way, Goes);
				Pieces = In.Kit.Draw(F / 20.0, Eye());
			}
			std::vector<std::pair<double, double>> Row; // (from where to where each stands along her way: smoke fills the middle three quarters of its picture)
			for (int I = 0; I < Pieces; ++I)
			{
				if (In.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)] != 2.0f) { continue; }
				double From = 1.0e9, To = -1.0e9;
				for (int K = 0; K < In.Kit.PerPuff(); ++K)
				{
					const double X = In.Kit.Points()[static_cast<size_t>(I * In.Kit.PerPuff() + K)].X;
					From = std::min(From, X);
					To = std::max(To, X);
				}
				Row.emplace_back(From + 0.125 * (To - From), To - 0.125 * (To - From));
			}
			std::sort(Row.begin(), Row.end());
			Puffs[Thick] = Row.size();
			for (size_t K = 1; K < Row.size(); ++K)
			{
				Row[K].second = std::max(Row[K].second, Row[K - 1].second);
				Widest[Thick] = std::max(Widest[Thick], Row[K].first - Row[K - 1].second);
			}
		}
		Check(Puffs[1] < Puffs[0] && Puffs[1] > 5, "in a thick fight fewer puffs carry a gun's fire", Fmt("%.0f in 10 s, %.0f in a quiet sea", static_cast<double>(Puffs[1]), static_cast<double>(Puffs[0])));
		Check(Widest[0] < 0.5 && Widest[1] < 0.5, "and they are one string of smoke behind her all the same", Fmt("%.1f m of clear air between two of them at most, %.1f in a quiet sea", Widest[1], Widest[0]));
	}
	{
		// (a destroyer whose A gun burns and who is losing her way at once, from 17 m/s to 6 in seven seconds, as one that breaks in two
		// does: her flames ran on at the way she had made when each came out, metres before her, and the smoke of so small a fire left it
		// as one red ball after another)
		Scene One(true, true, Vec(2.0, 3.0, 0.0));
		Battle::HullMouth Mouth;
		Mouth.At = Vec(0.0, 0.0, 9.0);
		Mouth.Way = Vec(0.0, 0.0, 1.0);
		Mouth.Wide = 1.3;
		Mouth.High = 1.0;
		Mouth.Seconds = 60.0;
		Mouth.bFire = true;
		One.Kit.HullSmoke(0.0, 5, Mouth);
		double X = 0.0, Furthest = 0.0, Reddest = 0.0;
		int Flames = 0;
		for (int F = 0; F <= 400; ++F)
		{
			const double Now = F / 20.0, Speed = Now < 8.0 ? 17.0 : 17.0 / (1.0 + 0.26 * (Now - 8.0));
			X += Speed / 20.0;
			One.Kit.HullSmokeMove(Now, 5, Vec(X, 0.0, 9.0), Mouth.Way, Vec(Speed, 0.0, 0.0));
			Battle::View V = Eye();
			V.Eye = V.Eye + Vec(X, 0.0, 0.0);
			const int Pieces = One.Kit.Draw(Now, V);
			for (int I = 0; I < Pieces; ++I)
			{
				const float Film = One.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)];
				const size_t First = static_cast<size_t>(I * One.Kit.PerPuff());
				if (Film == 1.0f)
				{
					++Flames;
					Furthest = std::max(Furthest, std::fabs(One.Kit.Points()[First].X - X));
				}
				else if (Film == 2.0f)
				{
					const uint8_t* C = &One.Kit.Colours()[First * 4];
					Reddest = std::max(Reddest, (static_cast<double>(C[0]) - C[2]) / 255.0 * C[3] / 255.0);
				}
			}
		}
		Check(Flames > 40 && Furthest < 1.5, "a burning gun's flames stay in it as she loses her way", Fmt("%.0f of them seen, %.1f m off it at most", static_cast<double>(Flames), Furthest));
		Check(Reddest < 0.12, "and the smoke that leaves it is smoke, no red ball", Fmt("%.2f redder than blue at most%.0s", Reddest, 0.0));
	}
	{
		// (a destroyer at 33 knots against a fresh wind: her puffs stood a whole width apart, a row of black balls, until each was
		// drawn out along her smoke, the row's drawn. Of 60 metres behind the gun, how much is under the thick middle of fewer than two puffs)
		double Bare[2] = {};
		size_t Puffs[2] = {};
		bool bAlong = true;
		for (int Drawn = 0; Drawn < 2; ++Drawn)
		{
			Scene In(true, true, Vec(-8.0, 0.0, 0.0));
			if (!Drawn)
			{
				LandJson::Json Before;
				LandJson::Parse("{ \"hull_smoke\": { \"drawn\": 1 } }", Before, Error);
				In.Recipe.Walk(Before, "");
			}
			const Vec Goes(17.0, 0.0, 0.0);
			Battle::HullMouth Mouth;
			Mouth.At = Vec(-120.0, 0.0, 8.0);
			Mouth.Way = Vec(0.0, 0.0, 1.0);
			Mouth.Wide = 2.6;
			Mouth.High = 2.0;
			Mouth.Seconds = 60.0;
			In.Kit.HullSmoke(0.0, 5, Mouth);
			int Looks = 0;
			for (int F = 0; F <= 240; ++F)
			{
				const Vec Gun = Mouth.At + Goes * (F / 20.0);
				In.Kit.HullSmokeMove(F / 20.0, 5, Gun, Mouth.Way, Goes);
				const int Pieces = In.Kit.Draw(F / 20.0, Eye());
				if (F < 120 || F % 10 != 0) { continue; }
				for (double Back = 4.0; Back < 64.0; Back += 0.5)
				{
					int Over = 0;
					for (int I = 0; I < Pieces; ++I)
					{
						if (In.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)] != 2.0f) { continue; }
						double From = 1.0e9, To = -1.0e9, Low = 1.0e9, High = -1.0e9;
						for (int K = 0; K < In.Kit.PerPuff(); ++K)
						{
							const auto& Point = In.Kit.Points()[static_cast<size_t>(I * In.Kit.PerPuff() + K)];
							From = std::min(From, static_cast<double>(Point.X));
							To = std::max(To, static_cast<double>(Point.X));
							Low = std::min(Low, static_cast<double>(Point.Z));
							High = std::max(High, static_cast<double>(Point.Z));
						}
						bAlong = bAlong && (!Drawn || F < 239 || Gun.X - 0.5 * (From + To) < 30.0 || To - From > High - Low);
						Over += std::fabs(Gun.X - Back - 0.5 * (From + To)) < 0.25 * (To - From) ? 1 : 0;
					}
					Bare[Drawn] += Over < 2 ? 1.0 : 0.0;
					++Looks;
				}
				Puffs[Drawn] = static_cast<size_t>(Pieces);
			}
			Bare[Drawn] /= Looks;
		}
		Check(Bare[1] < 0.12 && Bare[1] < 0.5 * Bare[0], "off a destroyer at full speed against the wind it is one streamer, no row of balls", Fmt("%.0f %% of it is thin, %.0f %% as each was round", 100.0 * Bare[1], 100.0 * Bare[0]));
		Check(bAlong && Puffs[1] <= Puffs[0] + Puffs[0] / 20, "her puffs lie along it, and there are hardly more of them", Fmt("%.0f, %.0f before", static_cast<double>(Puffs[1]), static_cast<double>(Puffs[0])));
	}
	{
		// (a ship that has lost her way burns in a fresh wind: her guns' smoke climbs as it goes, and the puffs drawn out level hung
		// over each other like plates. How far they lie from the way the smoke goes, in degrees; and in hardly any wind, in the
		// thick of a battle where fewer are laid, how much of its climb is under the thick middle of no puff at all)
		double Off = 0.0, Bare = 0.0;
		int Shots = 0, Looks = 0;
		size_t Most = 0;
		for (int Thick = 0; Thick < 2; ++Thick)
		{
			Scene In(true, true, Thick ? Vec(-2.0, 0.0, 0.0) : Vec(-8.0, 0.0, 0.0));
			for (int K = 0; K < (Thick ? 3500 : 0); ++K)
			{
				Bit Other;
				Other.Life = 1.0e6;
				Other.From = Vec(0.0, 9000.0 + K, 5.0);
				Other.R0 = Other.R1 = 0.1;
				In.Kit.Bits.push_back(Other);
			}
			Battle::HullMouth Mouth;
			Mouth.At = Vec(0.0, 0.0, 8.0);
			Mouth.Way = Vec(0.0, 0.0, 1.0);
			Mouth.Wide = 2.6;
			Mouth.High = 2.0;
			Mouth.Seconds = 60.0;
			In.Kit.HullSmoke(0.0, 5, Mouth);
			for (int F = 0; F <= 400; ++F)
			{
				In.Kit.HullSmokeMove(F / 20.0, 5, Mouth.At, Mouth.Way, Vec());
				const int Pieces = In.Kit.Draw(F / 20.0, Eye());
				if (F < 160 || F % 10 != 0) { continue; }
				struct Piece { double X, Z, Tilt, Drawn, Half; };
				std::vector<Piece> Here;
				for (int I = 0; I < Pieces; ++I)
				{
					if (In.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)] != 2.0f) { continue; }
					const int N = In.Kit.PerPuff();
					double X = 0.0, Z = 0.0, Xx = 0.0, Zz = 0.0, Xz = 0.0;
					for (int K = 0; K < N; ++K)
					{
						const auto& Point = In.Kit.Points()[static_cast<size_t>(I * N + K)];
						X += Point.X / N;
						Z += Point.Z / N;
					}
					for (int K = 0; K < N; ++K)
					{
						const auto& Point = In.Kit.Points()[static_cast<size_t>(I * N + K)];
						Xx += (Point.X - X) * (Point.X - X) / N;
						Zz += (Point.Z - Z) * (Point.Z - Z) / N;
						Xz += (Point.X - X) * (Point.Z - Z) / N;
					}
					const double Mean = 0.5 * (Xx + Zz), Apart = std::hypot(0.5 * (Xx - Zz), Xz);
					Here.push_back({X, Z, 0.5 * std::atan2(2.0 * Xz, Xx - Zz), std::sqrt((Mean + Apart) / std::max(Mean - Apart, 1.0e-9)), std::sqrt(Zz)});
				}
				if (Thick)
				{
					Most = std::max(Most, Here.size());
					for (double Up = 12.0; Up < 28.0; Up += 0.25, ++Looks)
					{
						bool bUnder = false;
						for (const Piece& One : Here) { bUnder = bUnder || std::fabs(One.Z - Up) < 0.6 * One.Half; }
						Bare += bUnder ? 0.0 : 1.0;
					}
					continue;
				}
				// (the line through their middles is the way the smoke goes; the long ones' own lean beside it)
				double N = 0.0, X = 0.0, Z = 0.0, Xx = 0.0, Xz = 0.0, Leans = 0.0;
				for (const Piece& One : Here)
				{
					if (One.Drawn < 1.5 || One.X > -8.0 || One.X < -45.0) { continue; }
					N += 1.0;
					X += One.X;
					Z += One.Z;
					Xx += One.X * One.X;
					Xz += One.X * One.Z;
					Leans += One.Tilt;
				}
				if (N < 8.0) { continue; }
				Off += std::fabs(Leans / N - std::atan((N * Xz - X * Z) / std::max(N * Xx - X * X, 1.0e-9))) * 57.29577951;
				++Shots;
			}
		}
		Check(Shots > 20 && Off / std::max(Shots, 1) < 7.0, "off a ship that lies still the puffs lie along the smoke as it climbs, not level like plates", Fmt("%.1f degrees off it, in %.0f pictures", Off / std::max(Shots, 1), static_cast<double>(Shots)));
		Check(Bare / std::max(Looks, 1) < 0.05 && Most < 40, "and in the thick of a battle, in hardly any wind, it climbs as one", Fmt("%.0f %% of the climb is bare, %.0f puffs at most", 100.0 * Bare / std::max(Looks, 1), static_cast<double>(Most)));
	}
	{
		// (a cut of the film from two miles off to right beside a burning gun: the smoke stood as it had been laid for the far
		// eye, a few big puffs with clear air between, until new smoke had taken its place. One is watched from close by all
		// along, the other from afar until the twelfth second; a tenth of a second later, how much of 40 metres is thin)
		double Bare[2] = {};
		int Puffs[2] = {}, After[2] = {};
		for (int Cut = 0; Cut < 2; ++Cut)
		{
			Scene In(true, true, Vec(-6.0, 0.0, 0.0));
			const Vec Goes(10.0, 0.0, 0.0);
			Battle::HullMouth Mouth;
			Mouth.At = Vec(-120.0, 0.0, 8.0);
			Mouth.Way = Vec(0.0, 0.0, 1.0);
			Mouth.Wide = 2.6;
			Mouth.High = 2.0;
			Mouth.Seconds = 60.0;
			In.Kit.HullSmoke(0.0, 5, Mouth);
			for (int F = 0; F <= 280; ++F)
			{
				const Vec Gun = Mouth.At + Goes * (F / 20.0);
				Battle::View V = Eye();
				if (Cut && F < 240) { V.Eye = Vec(0.0, -3200.0, 24.0); }
				In.Kit.HullSmokeMove(F / 20.0, 5, Gun, Mouth.Way, Goes);
				const int Pieces = In.Kit.Draw(F / 20.0, V);
				if (F == 280) { After[Cut] = Pieces; }
				if (F != 242) { continue; }
				Puffs[Cut] = Pieces;
				int Looks = 0;
				for (double Back = 4.0; Back < 44.0; Back += 0.5, ++Looks)
				{
					int Over = 0;
					for (int I = 0; I < Pieces; ++I)
					{
						if (In.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)] != 2.0f) { continue; }
						double From = 1.0e9, To = -1.0e9;
						for (int K = 0; K < In.Kit.PerPuff(); ++K)
						{
							const double X = In.Kit.Points()[static_cast<size_t>(I * In.Kit.PerPuff() + K)].X;
							From = std::min(From, X);
							To = std::max(To, X);
						}
						Over += std::fabs(Gun.X - Back - 0.5 * (From + To)) < 0.25 * (To - From) ? 1 : 0;
					}
					Bare[Cut] += Over < 2 ? 1.0 : 0.0;
				}
				Bare[Cut] /= Looks;
			}
		}
		Check(Bare[1] < Bare[0] + 0.05, "a cut from two miles off to beside her finds her smoke whole", Fmt("%.0f %% of it is thin, %.0f %% watched from close by all along", 100.0 * Bare[1], 100.0 * Bare[0]));
		Check(Puffs[1] < 1.6 * Puffs[0] && After[1] < 1.4 * After[0], "with no heap of puffs, and fewer two seconds on", Fmt("%.0f %% of what it has watched from close by, then %.0f %%", 100.0 * Puffs[1] / Puffs[0], 100.0 * After[1] / After[0]));
	}
	{
		// (SetSmokePaint: how much of its own colour filmed smoke keeps in the hour's light)
		double Brown[3] = {};
		uint64_t Sums[3] = {};
		for (int Way = 0; Way < 3; ++Way)
		{
			Scene In(true);
			if (Way > 0) { In.Kit.SetSmokePaint(Way == 1 ? 1.0 : 0.25); }
			Battle::HullMouth Mouth;
			Mouth.Way = Vec(0.0, 0.0, 1.0);
			Mouth.At = Vec(0.0, 0.0, 14.0);
			In.Kit.HullSmoke(0.0, 5, Mouth);
			int Pieces = 0;
			for (int F = 0; F <= 160; ++F)
			{
				// (out after five seconds: what hangs then has no fire left in it, whose own light is no paint)
				if (F == 100) { In.Kit.HullSmokeOut(5); }
				In.Kit.HullSmokeMove(F / 20.0, 5, Mouth.At, Mouth.Way, Vec());
				Battle::View Night = Eye();
				Night.SmokeLight = TheaterFx::Rgb(0.30f, 0.36f, 0.46f);
				Night.SunLight = TheaterFx::Rgb(0.10f, 0.12f, 0.16f);
				Pieces = In.Kit.Draw(F / 20.0, Night);
			}
			Sums[Way] = SumOf(In.Kit, Pieces);
			double Many = 0.0;
			for (int I = 0; I < Pieces; ++I)
			{
				if (In.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)] != 2.0f) { continue; }
				const auto* Seen = &In.Kit.Colours()[static_cast<size_t>(I * In.Kit.PerPuff()) * 4];
				Brown[Way] += static_cast<double>(Seen[0]) - static_cast<double>(Seen[2]);
				Many += 1.0;
			}
			Brown[Way] /= std::max(Many, 1.0);
		}
		Check(Sums[0] == Sums[1], "smoke that keeps all its own colour: what was never asked, to the byte", "");
		Check(Brown[2] < Brown[0] - 4.0 && Brown[2] < 1.0, "a quarter of it, by night: grey as the moon's light and not brown", Fmt("%.1f redder than blue, %.1f with all of it", Brown[2], Brown[0]));
	}
	{
		// (SetSmokeNight: how much of the night's light the smoke of a fire gives back once it has drifted off)
		uint64_t Sums[2][2] = {};
		double Grey[2][2] = {}; // (asked for or not; the eldest quarter of it, the youngest)
		for (int Hour = 0; Hour < 2; ++Hour)
		{
			for (int Way = 0; Way < 2; ++Way)
			{
				Scene In(true);
				if (Way > 0) { In.Kit.SetSmokeNight(0.1); }
				Battle::HullMouth Mouth;
				Mouth.Way = Vec(0.0, 0.0, 1.0);
				Mouth.At = Vec(0.0, 0.0, 14.0);
				In.Kit.HullSmoke(0.0, 5, Mouth);
				int Pieces = 0;
				for (int F = 0; F <= 240; ++F)
				{
					In.Kit.HullSmokeMove(F / 20.0, 5, Mouth.At, Mouth.Way, Vec());
					Battle::View Now = Eye();
					if (Hour > 0)
					{
						Now.SmokeLight = TheaterFx::Rgb(0.30f, 0.36f, 0.46f);
						Now.SunLight = TheaterFx::Rgb(0.0f, 0.0f, 0.0f);
					}
					Pieces = In.Kit.Draw(F / 20.0, Now);
				}
				Sums[Hour][Way] = SumOf(In.Kit, Pieces);
				std::vector<std::pair<double, double>> Seen; // (how far down the wind, how bright)
				for (int I = 0; I < Pieces; ++I)
				{
					if (In.Kit.Films()[static_cast<size_t>(I * Battle::FilmTold)] != 2.0f) { continue; }
					const size_t O = static_cast<size_t>(I * In.Kit.PerPuff());
					const auto* Ink = &In.Kit.Colours()[O * 4];
					Seen.emplace_back((In.Kit.Points()[O] - Mouth.At).Length(), (Ink[0] + Ink[1] + Ink[2]) / 3.0);
				}
				std::sort(Seen.begin(), Seen.end());
				const size_t Part = std::max<size_t>(1, Seen.size() / 4);
				if (Hour > 0)
				{
					for (size_t I = 0; I < Part && I < Seen.size(); ++I)
					{
						Grey[Way][1] += Seen[I].second / static_cast<double>(Part);
						Grey[Way][0] += Seen[Seen.size() - 1 - I].second / static_cast<double>(Part);
					}
				}
			}
		}
		Check(Sums[0][0] == Sums[0][1], "by day it changes nothing, to the byte", "");
		Check(Grey[1][0] > Grey[0][0] + 4.0 && Grey[1][0] - Grey[0][0] > 1.5 * (Grey[1][1] - Grey[0][1]), "by night what has drifted off the fire is no black hole, and over the fire it stays black",
			Fmt("the old smoke %.1f, %.1f before", Grey[1][0], Grey[0][0]) + Fmt("; the young %.1f, %.1f", Grey[1][1], Grey[0][1]));
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
