// A soldier's own anti-tank weapon in a land battle (release 2, the row launchers: Content/Effects/battle-fx-land-launchers.json
// over the recipe; TheaterFxCore's HandShot), with the game's own recipe and the kit's own code, no engine. Run by run.sh.
//
//   - without the overlay, or without the filmed fires, a shot named "at_gun:rocket88" is the towed gun's flash, to the byte;
//   - a towed gun's own flash is the same with the overlay and without;
//   - a rocket launcher's fire and smoke go out behind the man, a little in front of him; a spring launcher has no fire behind;
//     an anti-tank rifle's flash stays at its muzzle, some of it to each side; a rifle grenade's too, and it is smaller;
//   - the fire is out in a sixth of a second, the smoke gone by the recipe's time;
//   - dust only near dry ground; every number is a number; no shot lays more than 40 pieces.
//
//     land_launchers_test <battle-fx.json> <battle-fx-land-launchers.json>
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

	constexpr double Step = 1.0 / 30.0;
	const Vec Up(0.0, 0.0, 1.0), Aim(1.0, 0.0, 0.0);
	int Checks = 0, Failed = 0;

	void Check(const std::string& What, bool bPassed)
	{
		++Checks;
		Failed += bPassed ? 0 : 1;
		std::printf("  %s %s\n", bPassed ? "ok  " : "FAIL", What.c_str());
	}

	double Ground(void*, double, double)
	{
		return 0.0;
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

	/** What one shot from the origin, its muzzle Z over the ground, lays in five seconds and more. */
	struct Shot
	{
		uint64_t Sum = 14695981039346656037ull;
		int Most = 0;
		double Behind = 0.0, Ahead = 0.0, Left = 0.0, Right = 0.0; // the hot pieces' farthest middles, metres
		double SmokeBehind = 0.0, SmokeAhead = 0.0, HotLast = 0.0, Last = 0.0;
		int Low = 0; // pieces whose middle is under 0.45 m in the first second (dust)
		bool bNumbers = true;
	};

	Shot Fire(const FxLamps::JsonRecipe& Recipe, const char* Name, double Z, const char* On, bool bFilm = true)
	{
		Battle Kit;
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetLandGrade(true);
		Kit.SetSoftContact(0.1);
		Kit.SetFilmFires(bFilm, false);
		Kit.SetFilmBursts(bFilm);
		Battle::View V;
		V.Eye = Vec(0.0, -9.0, 1.6);
		V.Forward = Vec(0.0, 1.0, 0.0);
		V.Right = Vec(-1.0, 0.0, 0.0);
		V.Up = Up;
		V.PixelsPerRadian = 1100.0;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Up);
		Shot S;
		Kit.Draw(0.9, V);
		Kit.Muzzle(1.0, Vec(0.0, 0.0, Z), Aim, Name, On, 0.0);
		for (int F = 0; F < 420; ++F)
		{
			const double Age = (F + 0.2) * Step;
			const int Puffs = std::max(Kit.Draw(1.0 + Age, V), 0);
			const size_t Each = static_cast<size_t>(Kit.PerPuff());
			S.Most = std::max(S.Most, Puffs);
			if (Puffs > 0) S.Last = Age;
			for (size_t I = 0; I < static_cast<size_t>(Puffs); ++I)
			{
				const Vec M = Kit.Points()[I * Each];
				const uint8_t* C = &Kit.Colours()[I * Each * 4];
				for (size_t K = 0; K < Each; ++K)
				{
					const Vec& P = Kit.Points()[I * Each + K];
					S.bNumbers = S.bNumbers && std::isfinite(P.X) && std::isfinite(P.Y) && std::isfinite(P.Z);
					const double Three[3] = { P.X, P.Y, P.Z };
					const unsigned char* B = reinterpret_cast<const unsigned char*>(Three);
					for (size_t N = 0; N < sizeof(Three); ++N) S.Sum = (S.Sum ^ B[N]) * 1099511628211ull;
				}
				for (size_t K = 0; K < Each * 4; ++K) S.Sum = (S.Sum ^ C[K]) * 1099511628211ull;
				const bool bFilmed = Kit.Films().size() > I * Battle::FilmTold && Kit.Films()[I * Battle::FilmTold] == 2.0f;
				// (how brightly it is lit by its own fire: the smoke beside a flash is never over 0.6)
				const float Burns = bFilmed ? Kit.Films()[I * Battle::FilmTold + 5] : 0.0f;
				if (Burns > 0.65f)
				{
					S.HotLast = Age;
					S.Behind = std::max(S.Behind, -M.X);
					S.Ahead = std::max(S.Ahead, M.X);
					S.Left = std::max(S.Left, M.Y);
					S.Right = std::max(S.Right, -M.Y);
				}
				else if (Age > 0.3 && Age < 1.0)
				{
					S.SmokeBehind = std::max(S.SmokeBehind, -M.X);
					S.SmokeAhead = std::max(S.SmokeAhead, M.X);
				}
				S.Low += Age < 1.0 && M.Z < 0.45;
			}
		}
		return S;
	}
}

int main(int Count, char** Args)
{
	FxLamps::JsonRecipe Plain, Laid;
	if (Count < 3 || !ReadRecipe(Args[1], Plain) || !ReadRecipe(Args[1], Laid) || !ReadRecipe(Args[2], Laid)) return 2;
	const char* const Kinds[] = { "at_gun:rocket60", "at_gun:rocket88", "at_gun:spring", "at_gun:atrifle", "at_gun:grenade" };
	const uint64_t Towed = Fire(Plain, "at_gun", 1.1, "earth").Sum, TowedSoft = Fire(Plain, "at_gun", 1.1, "earth", false).Sum;
	Check("a towed gun's flash is the same with the overlay", Fire(Laid, "at_gun", 1.1, "earth").Sum == Towed);
	Check("an unknown weapon's name is the towed gun's flash", Fire(Laid, "at_gun:sling", 1.1, "earth").Sum == Towed);
	for (const char* const Other : { "rifle", "rifle:rifle", "rifle:grenade", "mg:star", "tank_gun:brake", "tank_gun:rocket88" })
	{
		Check(std::string(Other) + ": every other weapon's flash is the same with the overlay", Fire(Laid, Other, 1.1, "earth").Sum == Fire(Plain, Other, 1.1, "earth").Sum);
	}
	for (const char* const Kind : Kinds)
	{
		const std::string Name = Kind;
		Check(Name + ": without the overlay the towed gun's flash, to the byte", Fire(Plain, Kind, 1.1, "earth").Sum == Towed);
		Check(Name + ": without the filmed fires too", Fire(Laid, Kind, 1.1, "earth", false).Sum == TowedSoft);
		const Shot S = Fire(Laid, Kind, 1.1, "earth"), Wet = Fire(Laid, Kind, 1.1, "water"), High = Fire(Laid, Kind, 6.0, "earth"), Prone = Fire(Laid, Kind, 0.35, "earth");
		std::printf("  %s: %d pieces at most; fire %.2f m behind, %.2f ahead, %.2f and %.2f to the sides, out at %.2f s; smoke %.1f behind, %.1f ahead; all gone at %.1f s\n",
			Kind, S.Most, S.Behind, S.Ahead, S.Left, S.Right, S.HotLast, S.SmokeBehind, S.SmokeAhead, S.Last);
		Check(Name + ": the same shot is drawn the same twice", S.Sum == Fire(Laid, Kind, 1.1, "earth").Sum);
		Check(Name + ": every number is a number", S.bNumbers && Wet.bNumbers && High.bNumbers && Prone.bNumbers);
		Check(Name + ": no more than 40 pieces", S.Most > 0 && std::max(S.Most, Prone.Most) <= 40);
		Check(Name + ": there is fire, and it is out in a sixth of a second", S.HotLast > 0.0 && S.HotLast < 0.17);
		Check(Name + ": the smoke is gone in 9 s", S.Last < 9.0);
		Check(Name + ": no dust off water, nor from high up", Wet.Most <= S.Most && High.Low == 0);
		const bool bRocket = Name.find("rocket") != std::string::npos;
		if (bRocket)
		{
			Check(Name + ": its fire goes out behind him", S.Behind > 1.8 && S.Behind > 3.0 * S.Ahead && S.Ahead > 0.05);
			Check(Name + ": and most of its smoke", S.SmokeBehind > 2.5 && S.SmokeBehind > 1.3 * S.SmokeAhead);
		}
		else
		{
			Check(Name + ": no fire behind him", S.Behind < 0.35);
		}
		if (Name == "at_gun:atrifle") Check(Name + ": some of its flash goes to each side", S.Left > 0.15 && S.Right > 0.15 && S.Ahead > 0.25);
		if (Name == "at_gun:grenade") Check(Name + ": its flash and smoke are small and in front", S.Ahead > 0.1 && S.Ahead < 0.6 && S.SmokeAhead > 2.0 * S.SmokeBehind);
		if (Name == "at_gun:spring") Check(Name + ": hardly a flash", S.Ahead < 0.25);
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
