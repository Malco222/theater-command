// A smoke round's screen in a land battle as a film shows it (release 2, the row screenfilm:
// Content/Effects/battle-fx-land-screen.json over the recipe; TheaterFxCore's RollScreen and ScreenBillow), with the game's own
// recipe and the kit's own code, no engine. Run by run.sh.
//
//   - without the overlay every frame is as it was before the row, to the byte (run.sh holds the printed sum to golden-off.txt);
//   - with it, but without the filmed fires (the row landfire off), every frame is that same frame;
//   - fires, shells and a tank commander's smoke grenade are as they were, to the byte;
//   - every piece of a canister's screen is a piece of the filmed smoke, in still air, a breeze and a strong wind;
//   - it hides a standing man nearly as well as the soft one did, once it has built up;
//   - its stream winds from side to side with the gusts; and it leaves the canister low, not as balls in the air;
//   - it costs no more pieces, and it thins away at its end and never goes from one picture to the next;
//   - every number is a number.
//
//     land_smoke_screen_test <battle-fx.json> <battle-fx-land-screen.json>
//     (built with LAND_SMOKE_SCREEN_BEFORE: the sum only, against a kit older than the row)
#include "../fx_lamps/fx_lamps_recipe.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	constexpr double PerRadian = 1100.0;
	const Vec Up(0.0, 0.0, 1.0);

	double Ground(void*, double X, double Y)
	{
		return 0.02 * X - 0.01 * Y;
	}

	Vec On(double X, double Y, double Z = 0.0)
	{
		return Vec(X, Y, Ground(nullptr, X, Y) + Z);
	}

	bool ReadRecipe(const char* Path, FxLamps::JsonRecipe& Out)
	{
		std::ifstream File(Path);
		std::stringstream Text;
		Text << File.rdbuf();
		LandJson::Json Parsed;
		std::string Error;
		if (!LandJson::Parse(Text.str(), Parsed, Error))
		{
			std::printf("%s: %s\n", Path, Error.c_str());
			return false;
		}
		Out.Walk(Parsed, "");
		return true;
	}

	Battle::View Looking(const Vec& Eye, const Vec& At)
	{
		Battle::View V;
		V.Eye = Eye;
		V.Forward = (At - Eye).Unit(Vec(1.0, 0.0, 0.0));
		V.Right = Vec(-V.Forward.Y, V.Forward.X, 0.0).Unit(Vec(0.0, 1.0, 0.0)); // (the engine's own hand: Y to the right of X)
		V.Up = V.Forward.Cross(V.Right);
		if (V.Up.Z < 0.0)
		{
			V.Up = V.Up * -1.0;
		}
		V.PixelsPerRadian = PerRadian;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Up);
		return V;
	}

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, const Vec& Wind, bool bLand = true, bool bFilm = true)
	{
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetLandGrade(bLand);
		Kit.SetSoftContact(0.1);
		Kit.SetWind(Wind);
		Kit.SetFilmFires(bLand && bFilm, false);
		Kit.SetFilmBursts(bLand && bFilm);
	}

	struct Sum
	{
		uint64_t Is = 14695981039346656037ull;
		long Laid = 0;

		void Fold(const void* From, size_t Bytes)
		{
			const unsigned char* At = static_cast<const unsigned char*>(From);
			for (size_t I = 0; I < Bytes; ++I)
			{
				Is = (Is ^ At[I]) * 1099511628211ull;
			}
		}
		void Frame(Battle& Kit, double Now, const Battle::View& Eye)
		{
			const int Puffs = Kit.Draw(Now, Eye);
			Laid += Puffs;
			const size_t Points = static_cast<size_t>(Puffs) * static_cast<size_t>(Kit.PerPuff());
			for (size_t I = 0; I < Points; ++I)
			{
				const double Three[3] = { Kit.Points()[I].X, Kit.Points()[I].Y, Kit.Points()[I].Z };
				Fold(Three, sizeof(Three));
			}
			Fold(Kit.Colours().data(), Points * 4);
			Fold(Kit.Films().data(), std::min(Kit.Films().size(), static_cast<size_t>(Puffs) * Battle::FilmTold) * sizeof(float));
		}
	};

	/** A minute of a fight, its screens (bScreens) and all that the row must leave alone (bRest): the frames they make. */
	Sum Fight(const FxLamps::JsonRecipe& Recipe, bool bScreens, bool bRest, bool bFilm)
	{
		Sum All;
		Battle Kit;
		Begin(Kit, Recipe, Vec(2.6, 1.2, 0.0), true, bFilm);
		for (int Frame = 0; Frame < 720; ++Frame)
		{
			const double Now = Frame / 6.0;
			if (bScreens && Frame == 6) Kit.Screen(Now, On(0.0, 0.0), 18.0, 60.0, "canister", -1);
			if (bScreens && Frame == 30) Kit.Screen(Now, On(20.0, 4.0), 30.0, 50.0, "canister", -1);
			if (bScreens && Frame == 60) Kit.Screen(Now, On(-60.0, 40.0), 24.0, 60.0, "wp", -1);
			if (bRest && Frame == 0) Kit.Burn(Now, On(60.0, 20.0, 1.0), 2.6, 100.0, 1);
			if (bRest && Frame == 20) Kit.Screen(Now, On(-30.0, 10.0), 12.0, 40.0, "grenade", -1);
			if (bRest && Frame % 60 == 40) Kit.Shell(Now, On(40.0 - 0.1 * Frame, 30.0), "gun105", "field", false);
			All.Frame(Kit, Now, Frame % 2 ? Looking(Vec(-160.0, -100.0, 8.0), Vec(0.0, 0.0, 6.0)) : Looking(Vec(-30.0, -40.0, 3.0), Vec(0.0, 0.0, 3.0)));
		}
		return All;
	}
}

#ifndef LAND_SMOKE_SCREEN_BEFORE
namespace
{
	int Checks = 0, Failed = 0;

	void Check(const std::string& What, bool bPassed, const std::string& Why = "")
	{
		++Checks;
		Failed += bPassed ? 0 : 1;
		std::printf("  %s %s%s%s\n", bPassed ? "ok  " : "FAIL", What.c_str(), Why.empty() ? "" : ": ", Why.c_str());
	}

	std::string Said(const char* How, double A, double B = 0.0)
	{
		char Text[200];
		std::snprintf(Text, sizeof(Text), How, A, B);
		return Text;
	}

	bool bNumbers = true;

	/** What one frame shows of a screen, seen straight across the wind from Off metres. */
	struct Look
	{
		int Pieces = 0, Filmed = 0;
		double Hides = 0.0;          // (how much of a standing man's height it covers, over the stretch it is meant to screen)
		double Shows = 0.0;          // (all it shows: each piece's share, times its area)
		double Highest = 0.0;        // (its highest piece's middle, metres over the ground)
		double Aside = 0.0;          // (how far to the side its stream lies down the wind, metres)
	};

	Look See(Battle& Kit, double Now, const Vec& At, const Vec& Down, double Stretch)
	{
		const Vec Aside(-Down.Y, Down.X, 0.0);
		const Battle::View Eye = Looking(At + Down * (0.5 * Stretch) + Aside * -300.0 + Up * 3.0, At + Down * (0.5 * Stretch) + Up * 3.0);
		Look Is;
		Is.Pieces = Kit.Draw(Now, Eye);
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		constexpr int Along = 24, High = 4;
		std::vector<double> Clear(Along * High, 1.0);
		double Weight = 0.0;
		for (size_t I = 0; I < static_cast<size_t>(std::max(Is.Pieces, 0)); ++I)
		{
			const Vec* P = &Kit.Points()[I * Each];
			const uint8_t* C = &Kit.Colours()[I * Each * 4];
			const bool bFilm = Kit.Films().size() >= (I + 1) * Battle::FilmTold && Kit.Films()[I * Battle::FilmTold] == 2.0f;
			Is.Filmed += bFilm ? 1 : 0;
			Vec Mid;
			double Least[2] = { 1e9, 1e9 }, Most[2] = { -1e9, -1e9 };
			double Share = 0.0;
			for (size_t K = 0; K < Each; ++K)
			{
				bNumbers = bNumbers && std::isfinite(P[K].X) && std::isfinite(P[K].Y) && std::isfinite(P[K].Z);
				Mid = Mid + P[K] * (1.0 / static_cast<double>(Each));
				Share = std::max(Share, C[K * 4 + 3] / 255.0);
				const double On2[2] = { (P[K] - At).Dot(Down), P[K].Z - Ground(nullptr, P[K].X, P[K].Y) };
				for (int A = 0; A < 2; ++A)
				{
					Least[A] = std::min(Least[A], On2[A]);
					Most[A] = std::max(Most[A], On2[A]);
				}
			}
			// (the smoke fills the middle three quarters of its picture, or of its soft puff)
			const double R = 0.75 * 0.25 * ((Most[0] - Least[0]) + (Most[1] - Least[1]));
			const double X = (Mid - At).Dot(Down), Z = Mid.Z - Ground(nullptr, Mid.X, Mid.Y);
			Is.Shows += Share * R * R;
			Is.Highest = std::max(Is.Highest, Share > 0.05 ? Z : 0.0);
			if (X > 1.5 * Stretch && X < 3.0 * Stretch)
			{
				Is.Aside += (Mid - At).Dot(Aside) * Share * R * R;
				Weight += Share * R * R;
			}
			for (int A = 0; A < Along; ++A)
			{
				const double Dx = Stretch * (A + 0.5) / Along - X;
				if (std::fabs(Dx) >= R) continue;
				for (int H = 0; H < High; ++H)
				{
					const double Dz = 0.3 + 0.4 * H - Z;
					if (Dx * Dx + Dz * Dz < R * R) Clear[static_cast<size_t>(A * High + H)] *= 1.0 - Share * (1.0 - (Dx * Dx + Dz * Dz) / (R * R));
				}
			}
		}
		Is.Aside /= std::max(Weight, 1e-9);
		for (const double One : Clear) Is.Hides += (1.0 - One) / static_cast<double>(Clear.size());
		return Is;
	}

	struct Told
	{
		double Hides = 0.0, LeastHides = 1.0, Swing = 0.0, EarlyHigh = 0.0, Pieces = 0.0, Drop = 0.0;
		int Most = 0;
		bool bFilmed = true, bGone = false;
	};

	Told Screened(const FxLamps::JsonRecipe& Recipe, const Vec& Wind, double Across, double For)
	{
		Battle Kit;
		Begin(Kit, Recipe, Wind);
		const Vec At = On(0.0, 0.0);
		const Vec Down = Wind.Length() > 0.05 ? Vec(Wind.X, Wind.Y, 0.0).Unit(Vec(1.0, 0.0, 0.0)) : Vec(1.0, 0.0, 0.0);
		Kit.Screen(0.0, At, Across, For, "canister", -1);
		const double Stretch = Wind.Length() > 1.0 ? Across : 0.5 * Across;
		Told Is;
		double Last = 0.0, Peak = 0.0, Mean = 0.0, Square = 0.0;
		int Frames = 0;
		for (int F = 0; F < static_cast<int>(10.0 * (For + 60.0)); ++F)
		{
			const double T = F / 10.0;
			const Look L = See(Kit, T, At, Down, Stretch);
			Is.Most = std::max(Is.Most, L.Pieces);
			Is.bFilmed = Is.bFilmed && L.Filmed == L.Pieces;
			if (T < 3.0) Is.EarlyHigh = std::max(Is.EarlyHigh, L.Highest);
			if (T > 20.0 && T < 0.7 * For)
			{
				++Frames;
				Is.Hides += L.Hides;
				Is.LeastHides = std::min(Is.LeastHides, L.Hides);
				Mean += L.Aside;
				Square += L.Aside * L.Aside;
				Is.Pieces += L.Pieces;
			}
			Peak = std::max(Peak, L.Shows);
			Is.Drop = std::max(Is.Drop, (Last - L.Shows) / std::max(Peak, 1.0)); // (what goes from one picture to the next)
			Last = L.Shows;
			Is.bGone = L.Pieces == 0;
		}
		Is.Hides /= std::max(Frames, 1);
		Mean /= std::max(Frames, 1);
		Is.Swing = std::sqrt(std::max(0.0, Square / std::max(Frames, 1) - Mean * Mean));
		Is.Pieces /= std::max(Frames, 1);
		return Is;
	}

	void CheckScreens(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		struct Air { const char* Name; Vec Wind; };
		for (const Air& A : { Air{ "still air", Vec() }, Air{ "a breeze", Vec(2.6, 1.2, 0.0) }, Air{ "a strong wind", Vec(-7.0, 4.0, 0.0) } })
		{
			for (const double Across : { 18.0, 30.0 })
			{
				const std::string Name = std::string(A.Name) + Said(", a screen of %.0f m", Across);
				const Told Was = Screened(Plain, A.Wind, Across, 60.0), Is = Screened(Laid, A.Wind, Across, 60.0);
				std::printf("  %s: hides %.2f of a man, %.2f at the least (before %.2f, %.2f), swings aside by %.2f m (%.2f), %.1f m up in its first 3 s, %.0f pieces (%.0f), at most %d (%d), the most it loses in a tenth of a second %.4f (%.4f)\n",
					Name.c_str(), Is.Hides, Is.LeastHides, Was.Hides, Was.LeastHides, Is.Swing, Was.Swing, Is.EarlyHigh, Is.Pieces, Was.Pieces, Is.Most, Was.Most, Is.Drop, Was.Drop);
				Check(Name + ": every piece is the filmed smoke's", Is.bFilmed);
				Check(Name + ": it still hides a man", Is.Hides > 0.7 * Was.Hides && Is.LeastHides > 0.6 * Was.LeastHides);
				if (A.Wind.Length() > 1.0) Check(Name + ": it winds with the gusts", Is.Swing > (A.Wind.Length() > 6.0 ? 2.0 : 1.05) * Was.Swing);
				Check(Name + ": it starts low", Is.EarlyHigh < 5.0);
				Check(Name + ": hardly more pieces", Is.Most <= Was.Most * 11 / 10);
				Check(Name + ": it thins away", Is.Drop < 0.03 && Is.bGone);
			}
		}
	}
}
#endif

int main(int Count, char** Args)
{
	FxLamps::JsonRecipe Plain;
	if (Count < 2 || !ReadRecipe(Args[1], Plain))
	{
		std::printf("land_smoke_screen_test <battle-fx.json> <battle-fx-land-screen.json>\n");
		return 2;
	}
	const Sum Off = Fight(Plain, true, true, true);
	std::printf("without the overlay: %ld pieces laid in 720 frames, sum %016llx\n", Off.Laid, static_cast<unsigned long long>(Off.Is));
#ifndef LAND_SMOKE_SCREEN_BEFORE
	FxLamps::JsonRecipe Laid = Plain;
	if (Count < 3 || !ReadRecipe(Args[2], Laid))
	{
		return 2;
	}
	const Sum Rest = Fight(Plain, false, true, true), With = Fight(Laid, false, true, true), On_ = Fight(Laid, true, true, true);
	Check("fires, shells and a commander's grenade are the same to the byte with it", Rest.Is == With.Is && Rest.Laid == With.Laid && Rest.Laid > 0);
	Check("and the screens are not", On_.Is != Off.Is);
	const Sum Soft = Fight(Plain, true, true, false), SoftWith = Fight(Laid, true, true, false);
	Check("without the filmed fires it changes nothing", Soft.Is == SoftWith.Is && Soft.Laid == SoftWith.Laid);
	CheckScreens(Plain, Laid);
	Check("every number is a number", bNumbers);
	std::printf("land smoke screen: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
#else
	return 0;
#endif
}
