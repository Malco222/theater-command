// The shots of a land battle's big guns as a film shows them (Effects/TheaterFxCore's GunShot and SetFilmShots, release 2, the
// row gunfilm; the owner, 23 November 2026: "can we make the mussel flash realistic?", 24 December: "Make it look great"),
// with the game's own recipes and the kit's own code, no engine.
//
//   - a kit not asked for them, or not told a gun's calibre, fires every gun, look and ground as before, to the byte (run.sh
//     holds the printed sum to golden-film-off.txt);
//   - the pictures are shown when and as wide as shot.cpp took them (shot_shape.h);
//   - from every side, on every ground, a shot has one filmed cloud, from the shot until its smoke is gone: in one film but
//     where the eye goes round it, never backward, every number told of it in its range and every point a number; its
//     muzzle is the gun's;
//   - it never comes or goes at a stroke, and goes with the wind;
//   - its fire is out within a third of a second, and its dust lies low, comes off dry ground only, and only under a low gun;
//   - a braked gun shows the braked films, a larger gun has the larger cloud, no two shots are alike;
//   - a tank battle's shots take no more pieces and no more of the processor's time than before;
//   - the lens that comes into the smoke never has a sheet across it;
//   - rifles, machine guns and mortars fire as before; switched off in a fight, the next gun fires as before.
//
//     Tools/land_muzzle/run.sh [out folder]
//     land_muzzle_test <battle-fx.json> <battle-fx-guns.json> <battle-fx-land-guns.json>
//     (built with LAND_MUZZLE_BEFORE: the sum only, against a kit older than these)
#include "../fx_lamps/fx_lamps_recipe.h"
#include "shot_shape.h"

#include <algorithm>
#include <chrono>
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

	// (a slope, so that a piece which does not ask the ground shows)
	double Ground(void*, double X, double Y)
	{
		return 0.03 * X - 0.02 * Y;
	}

	Vec On(double X, double Y, double Up)
	{
		return Vec(X, Y, Ground(nullptr, X, Y) + Up);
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
		V.PixelsPerRadian = 1100.0;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Vec(0.0, 0.0, 1.0));
		return V;
	}

	const Vec Wind(2.6, 1.2, 0.0);

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe)
	{
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetLandGrade(true);
		Kit.SetSoftContact(0.1);
		Kit.SetWind(Wind);
		Kit.SetFilmFires(true, false);
	}

	/** Every gun the land battle fires, with its look; its calibre where the battle tells one (LandPlay's GunMm). */
	struct Gun
	{
		const char* Name;
		double Mm;
		double Up; // (its muzzle over the ground)
	};
	const Gun Guns[] = { { "tank_gun:brake", 75.0, 1.8 }, { "tank_gun", 85.0, 2.3 }, { "tank_gun", 45.0, 1.7 }, { "tank_gun:brake", 88.0, 2.2 }, { "at_gun:brake", 75.0, 1.0 },
		{ "at_gun", 57.0, 1.0 }, { "howitzer", 105.0, 1.5 }, { "howitzer:brake", 150.0, 2.4 } };
	const Gun Small[] = { { "rifle:rifle", 0.0, 1.4 }, { "mg:star", 0.0, 0.4 }, { "mg:cone", 0.0, 0.4 }, { "mg:tank", 0.0, 1.9 }, { "mg:smg", 0.0, 1.3 }, { "mortar", 0.0, 1.0 } };
	const char* const Grounds[] = { "earth", "mud", "rock", "sand", "snow", "town", "water", "woods" };

	uint64_t Folded(uint64_t Sum, const void* From, size_t Bytes)
	{
		const unsigned char* At = static_cast<const unsigned char*>(From);
		for (size_t I = 0; I < Bytes; ++I)
		{
			Sum = (Sum ^ At[I]) * 1099511628211ull;
		}
		return Sum;
	}

	void Fire(Battle& Kit, double Now, const Vec& At, const Vec& Way, const Gun& Of, const char* On_)
	{
#ifdef LAND_MUZZLE_BEFORE
		Kit.Muzzle(Now, At, Way, Of.Name, On_);
#else
		Kit.Muzzle(Now, At, Way, Of.Name, On_, Of.Mm);
#endif
	}

	/** Fourteen guns in turn, on every ground, a shot every fifth of a second, each its own way. */
	void Battery(Battle& Kit, int Frame, int From, int To)
	{
		if (Frame % 6 == 0 && Frame < 1500)
		{
			const int Shot = Frame / 6, Which = From + Shot % (To - From);
			const Gun& Of = Which < 8 ? Guns[Which] : Small[Which - 8];
			const double Turned = 0.7 * Shot;
			Fire(Kit, Frame * Step, On(17.0 * (Shot % 9) - 70.0, 23.0 * (Shot % 7), Of.Up), Vec(std::cos(Turned), std::sin(Turned), 0.04), Of, Grounds[(Shot / 14 + Shot) % 8]);
		}
	}

	Battle::View Watching(int Frame)
	{
		return Frame % 4 == 0 ? Looking(Vec(-60.0, -60.0, 6.0), Vec(0.0, 40.0, 2.0))
			: Frame % 4 == 1 ? Looking(Vec(-160.0, 40.0, 30.0), Vec(0.0, 60.0, 0.0))
			: Frame % 4 == 2 ? Looking(Vec(10.0, -30.0, 140.0), Vec(0.0, 60.0, 0.0))
			: Looking(Vec(900.0, 0.0, 60.0), Vec(0.0, 60.0, 5.0));
	}

	uint64_t FoldFrame(uint64_t Sum, const Battle& Kit, int Puffs)
	{
		const size_t Points = static_cast<size_t>(Puffs) * static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < Points; ++I)
		{
			const Vec& P = Kit.Points()[I];
			const double Three[3] = { P.X, P.Y, P.Z };
			Sum = Folded(Sum, Three, sizeof(Three));
		}
		return Folded(Sum, Kit.Colours().data(), Points * 4);
	}

	/** Every gun as the kit fires it without filmed shots: every point and colour of every frame, one sum. */
	void PrintPlainSum(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit;
		Begin(Kit, Recipe);
		uint64_t Sum = 14695981039346656037ull;
		long Laid = 0;
		for (int Frame = 0; Frame < 1800; ++Frame)
		{
			Battery(Kit, Frame, 0, 14);
			const int Puffs = Kit.Draw(Frame * Step, Watching(Frame));
			Laid += Puffs;
			Sum = FoldFrame(Sum, Kit, Puffs);
		}
		std::printf("without filmed shots: %ld pieces laid in 1800 frames, sum %016llx\n", Laid, static_cast<unsigned long long>(Sum));
	}
}

#ifndef LAND_MUZZLE_BEFORE
namespace
{
	int Checks = 0, Failed = 0;

	void Check(const std::string& What, bool bPassed, const std::string& Why = "")
	{
		++Checks;
		Failed += bPassed ? 0 : 1;
		std::printf("  %s %s%s%s\n", bPassed ? "ok  " : "FAIL", What.c_str(), Why.empty() ? "" : ": ", Why.c_str());
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0)
	{
		char Text[160];
		std::snprintf(Text, sizeof(Text), How, A, B, C);
		return Text;
	}

	/** One laid piece of a frame. */
	struct Shown
	{
		const Vec* Points;
		const uint8_t* Colours;
		const float* Film;
		int Ring;
		// (the picture's border goes round from its foot's left corner: FilmSpot)
		Vec Corner(int K) const { return Points[1 + Ring + K * Ring / 4]; }
		double Wide() const { return (Corner(1) - Corner(0)).Length(); }
		double Alpha() const { return Colours[3] / 255.0; }
		double Sees() const { return Alpha() * (1.0 - static_cast<double>(Film[4])); }
		bool bAhead() const { return static_cast<int>(Film[1]) / Battle::ShotFrames % 2 == 1; }
		/** Where the picture says that the muzzle is. */
		Vec Muzzle() const
		{
			const double Behind = static_cast<double>(bAhead() ? LandMuzzle::BehindAhead : LandMuzzle::BehindSide), Picture = std::fmod(static_cast<double>(Film[1]), Battle::ShotFrames);
			double Least = 0.0, Most = Battle::ShotLastsS;
			for (int I = 0; I < 40; ++I)
			{
				(Battle::ShotPicture(0.5 * (Least + Most)) < Picture ? Least : Most) = 0.5 * (Least + Most);
			}
			const double Shows = Battle::ShotWide(Least) * static_cast<double>(bAhead() ? LandMuzzle::AheadShows : 1.0f), Under = std::min(0.5, (Battle::ShotMuzzleM + 0.1) / (0.5 * Shows));
			return Corner(0) + (Corner(1) - Corner(0)) * Behind + (Corner(3) - Corner(0)) * Under;
		}
	};

	/** How far beside each other two places are to an eye, metres. */
	double Beside(const Vec& Eye, const Vec& A, const Vec& B)
	{
		const Vec In = (A - Eye).Unit(Vec(1.0, 0.0, 0.0)), To = B - A;
		return (To - In * To.Dot(In)).Length();
	}

	std::vector<Shown> Pieces(const Battle& Kit, int Puffs, float Kind)
	{
		std::vector<Shown> All;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(Puffs) && !Kit.Films().empty(); ++I)
		{
			if (Kit.Films()[I * Battle::FilmTold] == Kind)
			{
				All.push_back({ &Kit.Points()[I * Each], &Kit.Colours()[I * Each * 4], &Kit.Films()[I * Battle::FilmTold], Kit.Ring() });
			}
		}
		return All;
	}

	bool InRange(const Shown& B, int PerPuff)
	{
		bool bIs = B.Film[1] >= 0.0f && B.Film[1] <= 4.0f * Battle::ShotFrames - 1.0f && std::fabs(B.Film[2]) + B.Film[3] <= 1.0f && B.Film[3] >= 0.0f && B.Film[4] >= 0.0f && B.Film[4] < 1.0f && B.Film[5] == 0.0f;
		for (int I = 0; I < PerPuff; ++I)
		{
			bIs = bIs && std::isfinite(B.Points[I].X) && std::isfinite(B.Points[I].Y) && std::isfinite(B.Points[I].Z);
		}
		return bIs;
	}

	void CheckPictures()
	{
		bool bUp = true;
		double Was = -1.0, OffBy = 0.0, Wider = 0.0;
		for (int I = 0; I <= 1000; ++I)
		{
			const double Is = Battle::ShotPicture(I * 0.01);
			bUp = bUp && Is >= Was && Is >= 0.0 && Is < Battle::ShotFrames - 1.0;
			Was = Is;
		}
		Check("the film runs forward from its first picture and stops at its last", bUp && Battle::ShotPicture(0.0) == 0.0);
		for (int I = 0; I < LandMuzzle::Pictures; ++I)
		{
			const double At = static_cast<double>(LandMuzzle::ShotAtS(I));
			OffBy = std::max(OffBy, std::fabs(Battle::ShotPicture(At) - std::min(static_cast<double>(I), Battle::ShotFrames - 1.01)));
			Wider = std::max(Wider, std::fabs(Battle::ShotWide(At) - static_cast<double>(LandMuzzle::ShotWide(static_cast<float>(At)))));
		}
		Check("each picture shows when it was taken, and as wide", OffBy < 0.02 && Wider < 1e-4 && LandMuzzle::Pictures == Battle::ShotFrames && std::fabs(static_cast<double>(LandMuzzle::Lasts) - Battle::ShotLastsS) < 1e-6
			&& std::fabs(static_cast<double>(LandMuzzle::MuzzleM) - Battle::ShotMuzzleM) < 1e-6, Said("%.4f of a picture, %.5f m off", OffBy, Wider));
	}

	struct Seen
	{
		const char* Name;
		Vec From; // (from the muzzle, for a shot along X)
	};
	const Seen Eyes[] = { { "from the side", Vec(3.0, -16.0, 1.0) }, { "from the other side, high", Vec(6.0, 30.0, 18.0) }, { "from behind", Vec(-14.0, 3.0, 2.0) }, { "from ahead", Vec(60.0, -8.0, 0.5) },
		{ "from above", Vec(1.0, 1.0, 60.0) }, { "from afar", Vec(-250.0, -500.0, 40.0) } };

	void CheckGun(const FxLamps::JsonRecipe& Recipe, const Gun& Of)
	{
		const std::string Name = std::string(Of.Name) + Said(" %.0f mm: ", Of.Mm);
		const bool bBrake = std::string(Of.Name).find(":brake") != std::string::npos;
		bool bOne = true, bForward = true, bRange = true, bFilms = true;
		double Off = 0.0, Jump = 0.0, Lasts = 0.0, Longest = 0.0, Shortest = 1e9, Drifts = 1e9, FireS = 0.0, DustUp = 0.0;
		int WetDust = 0, DryDust = 1000, Most = 0;
		for (const char* On_ : Grounds)
		{
			for (const Seen& From : Eyes)
			{
				const bool bEarth = std::string(On_) == "earth";
				if (!bEarth && &From != &Eyes[0])
				{
					continue; // (the smoke is the same on each)
				}
				Battle Kit;
				Begin(Kit, Recipe);
				Kit.SetFilmShots(true);
				const Vec At = On(12.0, -9.0, Of.Up), Way(1.0, 0.0, 0.0);
				const Battle::View Eye = Looking(At + From.From, At + Vec(3.0, 0.0, 0.0));
				Kit.Draw(0.0, Eye);
				const double Shot = 5.0;
				double Film = -1.0, First = -1.0, Last = -1.0, Was = 0.0, Alpha = 0.0, WentX = 0.0;
				for (int Frame = 0; Frame < 1200; ++Frame)
				{
					const double Now = Shot + Frame * Step, Age = Now - Shot;
					if (Frame == 0)
					{
						Fire(Kit, Now, At, Way, Of, On_);
					}
					const int Puffs = Kit.Draw(Now, Eye);
					Most = std::max(Most, Puffs);
					const std::vector<Shown> All = Pieces(Kit, Puffs, 9.0f), Rest = Pieces(Kit, Puffs, 2.0f);
					// (what is left of the fire's pieces after its time is dust: low, along the ground)
					if (Frame == 12)
					{
						const int Dust = static_cast<int>(Rest.size());
						WetDust = std::string(On_) == "water" ? Dust : WetDust;
						DryDust = bEarth && &From == &Eyes[0] ? Dust : DryDust;
					}
					for (const Shown& B : Rest)
					{
						if (B.Film[5] > 0.02f)
						{
							FireS = std::max(FireS, Age);
						}
						if (Frame >= 12)
						{
							for (int I = 0; I < Kit.PerPuff(); ++I)
							{
								DustUp = std::max(DustUp, B.Points[I].Z - Ground(nullptr, B.Points[I].X, B.Points[I].Y));
							}
						}
					}
					const double Sees = All.empty() ? 0.0 : All[0].Sees();
					Jump = std::max(Jump, Frame > 1 ? std::fabs(Sees - Was) : 0.0);
					Was = Sees;
					bOne = bOne && All.size() <= 1;
					if (All.empty())
					{
						continue;
					}
					const Shown& B = All[0];
					First = First < 0.0 ? Now : First;
					bOne = bOne && (Last < 0.0 || Now - Last < 1.5 * Step);
					Last = Now;
					const double Picture = static_cast<double>(B.Film[1]) - (B.bAhead() ? Battle::ShotFrames : 0);
					bFilms = bFilms && (Picture >= 2.0 * Battle::ShotFrames) == bBrake;
					bForward = bForward && Picture >= Film;
					Film = Picture;
					Alpha = B.Alpha();
					bRange = bRange && InRange(B, Kit.PerPuff());
					const Vec Says = B.Muzzle();
					if (Age < 0.4)
					{
						Off = std::max(Off, Beside(Eye.Eye, At, Says));
					}
					WentX = Says.X - At.X;
				}
				Lasts = std::max(Lasts, Alpha);
				Longest = std::max(Longest, Last - First);
				Shortest = std::min(Shortest, Last - First);
				bOne = bOne && First >= 0.0 && First - Shot < 2.5 * Step;
				Drifts = std::min(Drifts, WentX);
			}
		}
		Check(Name + "one filmed cloud on every ground and from every side, from the shot to its end", bOne);
		Check(Name + "once through its own film, never backward", bForward && bFilms);
		Check(Name + "every number told of it is in its range, every point a number", bRange);
		Check(Name + "it comes out of the muzzle", Off < 0.25 + 0.15 * std::max(1.0, Of.Mm / 75.0), Said("%.2f m beside it at most in the first 0.4 s, wind and all", Off));
		Check(Name + "its smoke hangs", Shortest > 5.0 && Longest < 26.0, Said("%.1f to %.1f s", Shortest, Longest));
		Check(Name + "never comes or goes at a stroke", Jump < 0.09 && Lasts < 0.03, Said("%.3f of it a frame at most, %.3f in its last", Jump, Lasts));
		Check(Name + "goes off with the wind", Drifts > 5.0, Said("%.1f m", Drifts));
		Check(Name + "its fire is out in a third of a second", FireS > 0.0 && FireS < 0.34, Said("%.2f s", FireS));
		Check(Name + "dust off dry ground and none off water, and it lies low", WetDust == 0 && DryDust >= 3 && DustUp < 4.5 * std::max(1.0, Of.Mm / 75.0), Said("%.0f pieces and %.0f, up to %.1f m", DryDust, WetDust, DustUp));
		Check(Name + "never more than some thirty pieces", Most <= 34, std::to_string(Most));
	}

	void CheckSizes(const FxLamps::JsonRecipe& Recipe)
	{
		const auto WideOf = [&](double Mm)
		{
			Battle Kit;
			Begin(Kit, Recipe);
			Kit.SetFilmShots(true);
			const Vec At = On(0.0, 0.0, 2.0);
			const Battle::View Eye = Looking(At + Vec(3.0, -40.0, 2.0), At);
			Kit.Draw(0.0, Eye);
			double Sum = 0.0;
			for (int I = 0; I < 20; ++I)
			{
				Fire(Kit, 1.0 + 30.0 * I, At, Vec(1.0, 0.0, 0.0), { "tank_gun", Mm, 2.0 }, "earth");
				Kit.Draw(1.0 + 30.0 * I, Eye);
				const std::vector<Shown> All = Pieces(Kit, Kit.Draw(1.5 + 30.0 * I, Eye), 9.0f);
				Sum += All.empty() ? 0.0 : All[0].Wide() / 20.0;
			}
			return Sum;
		};
		const double Of37 = WideOf(37.0), Of75 = WideOf(75.0), Of88 = WideOf(88.0);
		Check("the larger the gun, the larger its cloud", Of37 > 5.0 && Of75 > 1.5 * Of37 && Of88 > 1.05 * Of75, Said("%.1f m of a 37, %.1f of a 75, %.1f of an 88, half a second after the shot", Of37, Of75, Of88));

		Battle Kit;
		Begin(Kit, Recipe);
		Kit.SetFilmShots(true);
		const Battle::View Eye = Looking(Vec(0.0, -260.0, 30.0), Vec(0.0, 0.0, 0.0));
		Kit.Draw(0.0, Eye);
		for (int I = 0; I < 12; ++I)
		{
			Fire(Kit, 1.0, On(22.0 * (I - 6), 0.0, 1.8), Vec(1.0, 0.0, 0.0), Guns[1], "earth");
		}
		Kit.Draw(1.0, Eye);
		const std::vector<Shown> All = Pieces(Kit, Kit.Draw(2.0, Eye), 9.0f);
		int Alike = 0;
		for (size_t I = 0; I < All.size(); ++I)
		{
			for (size_t J = 0; J < I; ++J)
			{
				Alike += std::fabs(All[I].Wide() / All[J].Wide() - 1.0) < 0.004 && std::fabs(All[I].Film[1] - All[J].Film[1]) < 0.02f ? 1 : 0;
			}
		}
		Check("a salvo of twelve has its twelve clouds, and at most a pair alike", All.size() == 12 && Alike <= 1, Said("%.0f clouds, %.0f pairs", static_cast<double>(All.size()), Alike));

		// (a gun on a ship's deck or a hill's edge, high over the ground: nothing to blow the dust off)
		Battle High;
		Begin(High, Recipe);
		High.SetFilmShots(true);
		High.Draw(0.0, Eye);
		Fire(High, 1.0, On(0.0, 0.0, 8.0), Vec(1.0, 0.0, 0.0), Guns[1], "earth");
		High.Draw(1.0, Eye);
		const size_t Dust = Pieces(High, High.Draw(1.5, Eye), 2.0f).size();
		Check("no dust under a gun eight metres up", Dust == 0, std::to_string(Dust));
	}

	/** Forty guns, one shot each some six seconds: a great tank battle. */
	void CheckFight(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kits[2];
		double Took[2] = { 0.0, 0.0 };
		long Laid[2] = { 0, 0 };
		int Most[2] = { 0, 0 };
		bool bRange = true;
		for (int K = 0; K < 2; ++K)
		{
			Begin(Kits[K], Recipe);
			Kits[K].SetFilmShots(K == 1);
			for (int Frame = 0; Frame < 1800; ++Frame)
			{
				const double Now = Frame * Step;
				if (Frame % 5 == 0 && Frame < 1500)
				{
					const int Shot = Frame / 5;
					const Gun& Of = Guns[Shot % 8];
					Fire(Kits[K], Now, On(31.0 * (Shot % 11) - 150.0, 29.0 * (Shot % 5), Of.Up), Vec(Shot % 2 == 0 ? 1.0 : -1.0, 0.2, 0.0), Of, "earth");
				}
				const auto From = std::chrono::steady_clock::now();
				const int Puffs = Kits[K].Draw(Now, Watching(Frame));
				Took[K] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
				Laid[K] += Puffs;
				Most[K] = std::max(Most[K], Puffs);
				for (const Shown& B : Pieces(Kits[K], Puffs, 9.0f))
				{
					bRange = bRange && K == 1 && InRange(B, Kits[K].PerPuff());
				}
			}
		}
		char Say[240];
		std::snprintf(Say, sizeof(Say), "%ld pieces, not %ld; at most %d a frame, not %d; %.0f ms in all, not %.0f", Laid[1], Laid[0], Most[1], Most[0], Took[1], Took[0]);
		Check("300 shots in 50 seconds take no more pieces and no more of the processor's time than before", bRange && Laid[1] < Laid[0] && Most[1] <= Most[0] && Took[1] < 1.05 * Took[0], Say);
	}

	void CheckLens(const FxLamps::JsonRecipe& Recipe)
	{
		double Closest = 0.0, Jump = 0.0;
		for (int Way = 0; Way < 2; ++Way)
		{
			double Was = -1.0;
			Battle Kit;
			Begin(Kit, Recipe);
			Kit.SetFilmShots(true);
			Kit.SetWind(Vec());
			const Vec At = On(0.0, 0.0, 2.0);
			Kit.Draw(0.0, Looking(At + Vec(4.0, -20.0, 0.0), At));
			Fire(Kit, 0.5, At, Vec(1.0, 0.0, 0.0), Guns[1], "earth");
			for (int Frame = 0; Frame < 120; ++Frame)
			{
				// (the lens flies straight through it: across, then along the bore from behind)
				const double Now = 1.0 + Frame * Step, Off = -20.0 + 0.25 * Frame;
				const Vec Eye = Way == 0 ? At + Vec(4.0, Off, 0.4) : At + Vec(Off, 0.3, 0.4), To = Way == 0 ? Vec(0.0, 100.0, 0.0) : Vec(100.0, 0.0, 0.0);
				const std::vector<Shown> All = Pieces(Kit, Kit.Draw(Now, Looking(Eye, Eye + To)), 9.0f);
				const double Alpha = All.empty() ? 0.0 : All[0].Alpha();
				const bool bIn = Way == 0 ? std::fabs(Off) < 0.5 : Off > 0.0 && Off < 6.0;
				Closest = bIn ? std::max(Closest, Alpha) : Closest;
				Jump = Was >= 0.0 && Off <= 0.0 ? std::max(Jump, std::fabs(Alpha - Was)) : Jump;
				Was = Alpha;
			}
		}
		Check("the smoke is never a sheet across the lens that comes into it", Closest <= 0.02 && Jump < 0.12, Said("%.2f of it there, %.3f a frame at most", Closest, Jump));
	}

	void CheckOthers(const FxLamps::JsonRecipe& Recipe)
	{
		bool bSame = true, bNone = true;
		Battle Was, Is;
		Begin(Was, Recipe);
		Begin(Is, Recipe);
		Is.SetFilmShots(true);
		uint64_t Sums[2] = { 1, 1 };
		for (int Frame = 0; Frame < 900; ++Frame)
		{
			Battery(Was, Frame, 8, 14);
			Battery(Is, Frame, 8, 14);
			const int A = Was.Draw(Frame * Step, Watching(Frame)), B = Is.Draw(Frame * Step, Watching(Frame));
			Sums[0] = FoldFrame(Sums[0], Was, A);
			Sums[1] = FoldFrame(Sums[1], Is, B);
			bSame = bSame && A == B;
			bNone = bNone && Pieces(Is, B, 9.0f).empty();
		}
		Check("rifles, machine guns and mortars fire as before", bSame && bNone && Sums[0] == Sums[1]);

		Battle Kit;
		Begin(Kit, Recipe);
		const Battle::View Eye = Looking(Vec(3.0, -30.0, 4.0), Vec(3.0, 0.0, 2.0));
		const auto After = [&](double Now)
		{
			Fire(Kit, Now, On(0.0, 0.0, 1.8), Vec(1.0, 0.0, 0.0), Guns[1], "earth");
			Kit.Draw(Now, Eye);
			return Pieces(Kit, Kit.Draw(Now + 0.5, Eye), 9.0f).size();
		};
		const size_t Plain = After(1.0);
		Kit.SetFilmShots(true);
		const size_t Filmed = After(100.0);
		Kit.SetFilmShots(false);
		const size_t Gone = Pieces(Kit, Kit.Draw(100.6, Eye), 9.0f).size(), Again = After(200.0);
		Kit.SetFilmShots(true);
		Kit.SetFilmFires(false, false);
		const size_t NoFires = After(300.0);
		Check("switched on and off in a fight, the next gun fires the other way; without the filmed fires none is filmed", Plain == 0 && Filmed == 1 && Gone == 0 && Again == 0 && NoFires == 0);
	}
}
#endif

int main(int Count, char** Words)
{
	FxLamps::JsonRecipe Recipe;
	if (Count < 3)
	{
		std::printf("usage: land_muzzle_test <battle-fx.json> <battle-fx-guns.json> <battle-fx-land-guns.json>\n");
		return 2;
	}
	for (int I = 1; I < Count; ++I)
	{
		if (!ReadRecipe(Words[I], Recipe))
		{
			return 2;
		}
	}
	PrintPlainSum(Recipe);
#ifndef LAND_MUZZLE_BEFORE
	CheckPictures();
	for (const Gun& Of : Guns)
	{
		CheckGun(Recipe, Of);
	}
	CheckSizes(Recipe);
	CheckFight(Recipe);
	CheckLens(Recipe);
	CheckOthers(Recipe);
	std::printf("land_muzzle_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
#else
	return 0;
#endif
}
