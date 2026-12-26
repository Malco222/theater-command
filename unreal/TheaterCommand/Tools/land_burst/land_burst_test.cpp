// The shell bursts of a land battle as moving pictures (Effects/TheaterFxCore's SetFilmBursts; the owner, 24 December 2026:
// "realistic like I'm watching a World War II movie", "Make it look great"), with the game's own recipe and the kit's own
// code, no engine.
//
//   - a kit not asked for them lays every size on every ground, on armour and in water as before, to the byte (run.sh holds the
//     printed sum to golden-film-off.txt), and Films() is empty;
//   - every size that has a cloud is one filmed piece on every ground, from the hit until its smoke is gone: in one film, never
//     backward and never past its last picture, every number told of it in its range and every point a number;
//   - it stands on the ground where it struck, as high as its row says, and keeps its smoke about as long as its row does;
//   - it never comes or goes at a stroke, and goes with the wind;
//   - clods still fly out of it, and it is a third of the pieces that it was, or fewer;
//   - on armour, in water and for a size without a cloud all is laid as without them;
//   - a barrage's bursts are not all alike, and take half the pieces and half the processor's time, or less;
//   - the lens that comes into one never has a sheet across it;
//   - switched off in the middle of a barrage, the next shells burst piece by piece.
//
//     Tools/land_burst/run.sh [out folder]
//     land_burst_test <battle-fx.json>        (built with LAND_BURST_BEFORE: the sum only, against a kit older than these)
#include "../fx_lamps/fx_lamps_recipe.h"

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

	Vec On(double X, double Y)
	{
		return Vec(X, Y, Ground(nullptr, X, Y));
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
	}

	const char* const Sizes[] = { "grenade", "light", "mortar", "gun75", "how105", "how150", "bomb250", "bomb500", "torpedo", "churn" };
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

	/** A shell every half a second, all sizes and grounds in turn, one in seven on armour. */
	void Barrage(Battle& Kit, int Frame)
	{
		if (Frame % 15 == 0 && Frame < 1500)
		{
			const int Shot = Frame / 15;
			Kit.Shell(Frame * Step, On(37.0 * (Shot % 9) - 150.0, 23.0 * (Shot % 7)), Sizes[Shot % 10], Grounds[(Shot / 10 + Shot) % 8], Shot % 7 == 3);
		}
	}

	Battle::View Watching(int Frame)
	{
		return Frame % 4 == 0 ? Looking(Vec(-60.0, -120.0, 6.0), Vec(0.0, 40.0, 4.0))
			: Frame % 4 == 1 ? Looking(Vec(-260.0, 40.0, 60.0), Vec(0.0, 60.0, 0.0))
			: Frame % 4 == 2 ? Looking(Vec(10.0, -30.0, 240.0), Vec(0.0, 60.0, 0.0))
			: Looking(Vec(900.0, 0.0, 60.0), Vec(0.0, 60.0, 5.0));
	}

	/** The barrage as the kit lays it without filmed bursts: every point and colour of every frame, one sum. */
	void PrintPlainSum(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit;
		Begin(Kit, Recipe);
		uint64_t Sum = 14695981039346656037ull;
		long Laid = 0;
		for (int Frame = 0; Frame < 1800; ++Frame)
		{
			Barrage(Kit, Frame);
			const int Puffs = Kit.Draw(Frame * Step, Watching(Frame));
			Laid += Puffs;
			const size_t Points = static_cast<size_t>(Puffs) * static_cast<size_t>(Kit.PerPuff());
			for (size_t I = 0; I < Points; ++I)
			{
				const Vec& P = Kit.Points()[I];
				const double Three[3] = { P.X, P.Y, P.Z };
				Sum = Folded(Sum, Three, sizeof(Three));
			}
			Sum = Folded(Sum, Kit.Colours().data(), Points * 4);
		}
		std::printf("without filmed bursts: %ld pieces laid in 1800 frames, sum %016llx\n", Laid, static_cast<unsigned long long>(Sum));
	}
}

#ifndef LAND_BURST_BEFORE
namespace
{
	int Checks = 0, Failed = 0;

	void Check(const std::string& What, bool bPassed, const std::string& Why = "")
	{
		++Checks;
		Failed += bPassed ? 0 : 1;
		std::printf("  %s %s%s%s\n", bPassed ? "ok  " : "FAIL", What.c_str(), Why.empty() ? "" : ": ", Why.c_str());
	}

	std::string Said(const char* How, double A, double B)
	{
		char Text[120];
		std::snprintf(Text, sizeof(Text), How, A, B);
		return Text;
	}

	/** One laid burst of a frame. */
	struct Shown
	{
		const Vec* Points;
		const uint8_t* Colours;
		const float* Film;
		int Ring;
		// (the picture's border goes round from its foot's left corner: FilmSpot)
		Vec Corner(int K) const { return Points[1 + Ring + K * Ring / 4]; }
		Vec Foot() const { return (Corner(0) + Corner(1)) * 0.5; }
		Vec Head() const { return (Corner(2) + Corner(3)) * 0.5; }
		double Wide() const { return (Corner(1) - Corner(0)).Length(); }
		double Alpha() const { return Colours[3] / 255.0; }
	};

	std::vector<Shown> Bursts(const Battle& Kit, int Puffs)
	{
		std::vector<Shown> All;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(Puffs) && !Kit.Films().empty(); ++I)
		{
			if (Kit.Films()[I * Battle::FilmTold] == 6.0f)
			{
				All.push_back({ &Kit.Points()[I * Each], &Kit.Colours()[I * Each * 4], &Kit.Films()[I * Battle::FilmTold], Kit.Ring() });
			}
		}
		return All;
	}

	bool InRange(const Shown& B, int PerPuff)
	{
		bool bIs = B.Film[1] >= 0.0f && B.Film[1] <= 2.0f * Battle::BurstFrames - 1.0f && std::fabs(B.Film[2]) + B.Film[3] <= 1.0f && B.Film[3] >= 0.0f && B.Film[4] >= 0.0f && B.Film[4] < 1.0f && B.Film[5] >= 0.0f && B.Film[5] <= 0.5f;
		for (int I = 0; I < PerPuff; ++I)
		{
			bIs = bIs && std::isfinite(B.Points[I].X) && std::isfinite(B.Points[I].Y) && std::isfinite(B.Points[I].Z);
		}
		return bIs;
	}

	void CheckPictures()
	{
		bool bUp = true;
		double Was = -1.0;
		for (int I = 0; I <= 2000; ++I)
		{
			const double Is = Battle::BurstPicture(I * 0.01);
			bUp = bUp && Is >= Was && Is >= 0.0 && Is < Battle::BurstFrames - 1.0;
			Was = Is;
		}
		Check("the film runs forward from its first picture and stops at its last", bUp && Battle::BurstPicture(0.0) == 0.0 && Was > Battle::BurstFrames - 1.1);
	}

	/** The row's own height, and how long its cloud stays (the recipe's crown_m, burst.linger). */
	struct Row
	{
		const char* Name;
		double LeastM, MostM, LeastS, MostS;
	};

	void CheckRow(const FxLamps::JsonRecipe& Recipe, const Row& Of)
	{
		const std::string Name = std::string(Of.Name) + ": ";
		bool bOne = true, bRange = true, bForward = true, bSeated = true, bClods = true;
		double Highest = 0.0, Lowest = 1e9, Longest = 0.0, Shortest = 1e9, Jump = 0.0, Lasts = 0.0, Drifts = 1e9, FewerAt = 0.0;
		for (const char* On_ : Grounds)
		{
			if (std::string(On_) == "water")
			{
				continue;
			}
			Battle Was, Is;
			Begin(Was, Recipe);
			Begin(Is, Recipe);
			Is.SetFilmBursts(true);
			const Vec At = On(12.0, -9.0);
			const Battle::View Eye = Looking(At + Vec(-3.0 * Of.MostM, -7.0 * Of.MostM, 1.7), At + Vec(0.0, 0.0, 0.4 * Of.MostM));
			Was.Draw(0.0, Eye);
			Is.Draw(0.0, Eye);
			const double Hit = 5.0;
			double Film = -1.0, First = -1.0, Last = -1.0, WasAlpha = 0.0, LastSeen = 0.0, OffX = 0.0;
			int WasMost = 0, IsMost = 0;
			for (int Frame = 0; Frame < 2400; ++Frame)
			{
				const double Now = Hit + Frame * Step, Age = Now - Hit;
				if (Frame == 0)
				{
					Was.Shell(Now, At, Of.Name, On_);
					Is.Shell(Now, At, Of.Name, On_);
				}
				WasMost = std::max(WasMost, Was.Draw(Now, Eye));
				const int Puffs = Is.Draw(Now, Eye);
				IsMost = std::max(IsMost, Puffs);
				const std::vector<Shown> All = Bursts(Is, Puffs);
				const double Alpha = All.empty() ? 0.0 : All[0].Alpha() * (1.0 - static_cast<double>(All[0].Film[4]));
				Jump = std::max(Jump, Frame > 1 ? std::fabs(Alpha - WasAlpha) : 0.0);
				WasAlpha = Alpha;
				bOne = bOne && All.size() <= 1;
				bClods = bClods && (Frame != 12 || static_cast<size_t>(Puffs) > All.size() + 4);
				if (All.empty())
				{
					continue;
				}
				const Shown& B = All[0];
				First = First < 0.0 ? Now : First;
				bOne = bOne && (Last < 0.0 || Now - Last < 1.5 * Step);
				Last = Now;
				const double Picture = static_cast<double>(B.Film[1]);
				bForward = bForward && Picture >= Film && (Film < 0.0 || (Film < Battle::BurstFrames) == (Picture < Battle::BurstFrames));
				Film = Picture;
				LastSeen = B.Alpha();
				bRange = bRange && InRange(B, Is.PerPuff());
				const Vec Foot = B.Foot();
				bSeated = bSeated && std::fabs(Foot.Z - Ground(nullptr, Foot.X, Foot.Y) + Of.MostM * Battle::BurstUnderM / Battle::BurstHighM) < 0.06 * Of.MostM + 0.1;
				if (Age < 0.5)
				{
					bSeated = bSeated && std::hypot(Foot.X - At.X, Foot.Y - At.Y) < 0.02 * Of.MostM + 0.1;
					const double High = (B.Head().Z - Foot.Z) * Battle::BurstHighM / Battle::BurstTallM;
					Highest = std::max(Highest, High);
					Lowest = std::min(Lowest, High);
				}
				OffX = Foot.X - At.X;
			}
			Drifts = std::min(Drifts, OffX);
			FewerAt = std::max(FewerAt, static_cast<double>(IsMost) / std::max(WasMost, 1));
			Lasts = std::max(Lasts, LastSeen);
			Longest = std::max(Longest, Last - First);
			Shortest = std::min(Shortest, Last - First);
			bOne = bOne && First >= 0.0 && First - Hit < 2.5 * Step;
		}
		Check(Name + "one filmed piece on every ground, from the hit to its end", bOne);
		Check(Name + "once through one film, never backward", bForward);
		Check(Name + "every number told of it is in its range, every point a number", bRange);
		Check(Name + "it stands on the ground where it struck", bSeated);
		Check(Name + "as high as its row", Highest <= 1.12 * Of.MostM && Lowest >= 0.90 * Of.LeastM, Said("%.1f to %.1f m", Lowest, Highest));
		Check(Name + "its smoke hangs about as long as its row's", Shortest >= Of.LeastS && Longest <= Of.MostS, Said("%.1f to %.1f s", Shortest, Longest));
		Check(Name + "never comes or goes at a stroke", Jump < 0.09 && Lasts < 0.03, Said("%.3f of it a frame at most, %.3f in its last", Jump, Lasts));
		Check(Name + "goes off with the wind", Drifts > 0.3, Said("%.1f m%.0s", Drifts, 0.0));
		Check(Name + "clods fly out of it", bClods);
		Check(Name + "a third of the pieces that it was, or fewer", FewerAt < 0.34, Said("%.2f of them%.0s", FewerAt, 0.0));
	}

	/** What is not filmed is laid as it was: on armour, in water, and a size that has no cloud. */
	void CheckOthers(const FxLamps::JsonRecipe& Recipe)
	{
		bool bSame = true, bNone = true;
		for (int Case = 0; Case < 5; ++Case)
		{
			const char* Size = Case < 3 ? "how105" : Case == 3 ? "churn" : "torpedo";
			const char* On_ = Case == 1 || Case == 3 ? "water" : "earth";
			const bool bArmour = Case == 0;
			if (Case == 2)
			{
				continue; // (the one that is filmed)
			}
			Battle Was, Is;
			Begin(Was, Recipe);
			Begin(Is, Recipe);
			Is.SetFilmBursts(true);
			const Battle::View Eye = Looking(Vec(0.0, -150.0, 10.0), Vec(0.0, 0.0, 5.0));
			Was.Shell(0.0, On(0.0, 0.0), Size, On_, bArmour);
			Is.Shell(0.0, On(0.0, 0.0), Size, On_, bArmour);
			for (int Frame = 0; Frame < 300; ++Frame)
			{
				const int A = Was.Draw(Frame * Step, Eye), B = Is.Draw(Frame * Step, Eye);
				bSame = bSame && A == B;
				bNone = bNone && Bursts(Is, B).empty();
				for (size_t I = 0; bSame && I < static_cast<size_t>(A * Was.PerPuff()); ++I)
				{
					bSame = Was.Points()[I].X == Is.Points()[I].X && Was.Points()[I].Y == Is.Points()[I].Y && Was.Points()[I].Z == Is.Points()[I].Z && Was.Colours()[I * 4 + 3] == Is.Colours()[I * 4 + 3];
				}
			}
		}
		Check("on armour, in water and without a cloud: laid as without them", bSame && bNone);
	}

	void CheckBarrage(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kits[2];
		double Took[2] = { 0.0, 0.0 };
		long Laid[2] = { 0, 0 };
		int Most[2] = { 0, 0 };
		bool bRange = true;
		for (int K = 0; K < 2; ++K)
		{
			Begin(Kits[K], Recipe);
			Kits[K].SetFilmBursts(K == 1);
			for (int Frame = 0; Frame < 1200; ++Frame)
			{
				const double Now = Frame * Step;
				if (Frame % 12 == 0 && Frame < 900)
				{
					const int Shot = Frame / 12;
					Kits[K].Shell(Now, On(31.0 * (Shot % 11) - 150.0, 29.0 * (Shot % 5)), Shot % 5 == 4 ? "how150" : Shot % 5 == 2 ? "mortar" : "how105", Shot % 3 == 1 ? "woods" : "earth");
				}
				const auto From = std::chrono::steady_clock::now();
				const int Puffs = Kits[K].Draw(Now, Watching(Frame));
				Took[K] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
				Laid[K] += Puffs;
				Most[K] = std::max(Most[K], Puffs);
				for (const Shown& B : Bursts(Kits[K], Puffs))
				{
					bRange = bRange && K == 1 && InRange(B, Kits[K].PerPuff());
				}
			}
		}
		char Say[200];
		std::snprintf(Say, sizeof(Say), "%ld pieces, not %ld; at most %d a frame, not %d; %.0f ms in all, not %.0f", Laid[1], Laid[0], Most[1], Most[0], Took[1], Took[0]);
		Check("a barrage of 75 shells takes half the pieces and half the processor's time, or less", bRange && Laid[1] * 2 < Laid[0] && Most[1] * 3 < Most[0] * 2 && Took[1] * 2.0 < Took[0], Say);
	}

	void CheckAlike(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit;
		Begin(Kit, Recipe);
		Kit.SetFilmBursts(true);
		const Battle::View Eye = Looking(Vec(0.0, -500.0, 30.0), Vec(0.0, 0.0, 10.0));
		for (int Shot = 0; Shot < 12; ++Shot)
		{
			Kit.Shell(0.0, On(40.0 * (Shot - 6), 0.0), "how105", "earth");
		}
		Kit.Draw(0.0, Eye);
		const int Puffs = Kit.Draw(1.0, Eye);
		const std::vector<Shown> All = Bursts(Kit, Puffs);
		int Alike = 0, Films = 0, Turned = 0;
		for (size_t I = 0; I < All.size(); ++I)
		{
			const bool bSecond = All[I].Film[1] >= static_cast<float>(Battle::BurstFrames), bTurned = All[I].Corner(1).X < All[I].Corner(0).X;
			Films += bSecond ? 1 : 0;
			Turned += bTurned ? 1 : 0;
			for (size_t J = 0; J < I; ++J)
			{
				const double Taller = (All[I].Head().Z - All[I].Foot().Z) / (All[J].Head().Z - All[J].Foot().Z), Wider = All[I].Wide() / All[J].Wide();
				Alike += bSecond == (All[J].Film[1] >= static_cast<float>(Battle::BurstFrames)) && bTurned == (All[J].Corner(1).X < All[J].Corner(0).X) && std::fabs(Taller - 1.0) < 0.02 && std::fabs(Wider - 1.0) < 0.02 ? 1 : 0;
			}
		}
		Check("a salvo of twelve has its twelve bursts", All.size() == 12, std::to_string(All.size()));
		Check("out of both films, some of them turned round", Films > 1 && Films < 11 && Turned > 1 && Turned < 11, std::to_string(Films) + " of the second, " + std::to_string(Turned) + " turned");
		Check("no more than one pair of them alike", Alike <= 1, std::to_string(Alike) + " pairs");
	}

	void CheckLens(const FxLamps::JsonRecipe& Recipe)
	{
		double Closest = 0.0, Was = -1.0, Jump = 0.0;
		Battle Kit;
		Begin(Kit, Recipe);
		Kit.SetFilmBursts(true);
		Kit.SetWind(Vec());
		Kit.Shell(0.0, On(0.0, 0.0), "how105", "earth");
		for (int Frame = 0; Frame < 120; ++Frame)
		{
			// (the lens flies straight through it)
			const double Now = 1.0 + Frame * Step, Y = -45.0 + 0.75 * Frame;
			const std::vector<Shown> All = Bursts(Kit, Kit.Draw(Now, Looking(Vec(0.0, Y, 5.0), Vec(0.0, Y + 100.0, 5.0))));
			const double Alpha = All.empty() ? 0.0 : All[0].Alpha();
			Closest = std::fabs(Y) < 1.5 ? std::max(Closest, Alpha) : Closest;
			Jump = Was >= 0.0 && Y <= 0.0 ? std::max(Jump, std::fabs(Alpha - Was)) : Jump;
			Was = Alpha;
		}
		Check("a burst is never a sheet across the lens that comes into it", Closest <= 0.0 && Jump < 0.12, Said("%.2f of it there, %.3f a frame at most", Closest, Jump));
	}

	/** From the general's height: the film's foot worn away where the ground would cut it, and the haze round it whole. */
	void CheckFromAbove(const FxLamps::JsonRecipe& Recipe)
	{
		// (the eye 80 m from it, this many degrees above the ground)
		const auto From = [](double Degrees) {
			const double A = Degrees * 3.14159265358979 / 180.0;
			return Looking(Vec(0.0, -80.0 * std::cos(A), 80.0 * std::sin(A)) + On(0.0, 0.0), On(0.0, 0.0));
		};
		double Foot[4] = {}, Head[4] = {};
		const double Degrees[4] = { 3.0, 10.0, 40.0, 65.0 };
		for (int K = 0; K < 4; ++K)
		{
			Battle Kit;
			Begin(Kit, Recipe);
			Kit.SetFilmBursts(true);
			Kit.SetWind(Vec());
			Kit.Shell(0.0, On(0.0, 0.0), "how105", "earth");
			const std::vector<Shown> All = Bursts(Kit, Kit.Draw(1.5, From(Degrees[K])));
			if (All.size() != 1)
			{
				Check("one burst seen from " + std::to_string(static_cast<int>(Degrees[K])) + " degrees", false);
				return;
			}
			// (as the material wears it, LAND_FILM_BURST_HLSL: V is 1 at the picture's foot)
			const auto Worn = [&](double V) { return std::clamp((All[0].Film[5] - (1.0 - V)) / 0.2, 0.0, 1.0); };
			Foot[K] = Worn(1.0);
			Head[K] = Worn(0.4);
		}
		Check("a burst stands thick on the ground from the side, its foot worn away from above, its head never",
			Foot[0] <= 0.0 && Foot[1] <= 0.02 && Foot[2] >= 1.0 && Foot[3] >= 1.0 && Head[0] + Head[1] + Head[2] + Head[3] <= 0.0, Said("%.2f at 10 degrees, %.2f at 40", Foot[1], Foot[2]));

		// (the same shell's plain pieces, on a house's ground: dust in a skirt round it)
		const auto Lay = [&](bool bWhole, double Angle, std::vector<Vec>& Points, int& Rim) {
			Battle Kit;
			Begin(Kit, Recipe);
			Kit.SetWholeHaze(bWhole);
			Kit.SetFilmBursts(true);
			Kit.SetWind(Vec());
			Kit.Shell(0.0, On(0.0, 0.0), "how105", "town");
			const int Puffs = Kit.Draw(2.5, From(Angle));
			Rim = Kit.PerPuff();
			Points.clear();
			for (int I = 0; I < Puffs; ++I)
			{
				// (the film's own piece aside: its foot is worn, not lifted)
				if (Kit.Films()[static_cast<size_t>(I) * Battle::FilmTold] != 6.0f)
				{
					Points.insert(Points.end(), Kit.Points().begin() + static_cast<std::ptrdiff_t>(I) * Rim, Kit.Points().begin() + static_cast<std::ptrdiff_t>(I + 1) * Rim);
				}
			}
			return Puffs;
		};
		for (const double Angle : { 6.0, 55.0 })
		{
			std::vector<Vec> Was, Is;
			int Rim = 0;
			const int Before = Lay(false, Angle, Was, Rim), After = Lay(true, Angle, Is, Rim);
			const Battle::View Eye = From(Angle);
			long Moved = 0;
			double CutWas = 0.0, CutIs = 0.0, Aside = 0.0, Wide = 0.0; // (metres that points of it lie under the ground, all told)
			for (size_t I = 0; Before == After && I < Is.size(); ++I)
			{
				const auto Under = [](const Vec& P) { return std::max(0.0, Ground(nullptr, P.X, P.Y) - P.Z); };
				if (I % static_cast<size_t>(Rim) == 0)
				{
					Wide = 0.0;
					for (size_t K = 1; K < static_cast<size_t>(Rim); ++K) Wide = std::max(Wide, (Was[I + K] - Was[I]).Length());
				}
				if (Wide < 0.6)
				{
					continue; // (a clod or a stone that lies there)
				}
				CutWas += Under(Was[I]);
				CutIs += Under(Is[I]);
				Moved += (Was[I] - Is[I]).Length() > 1e-9;
				Aside = std::max(Aside, 1.0 - (Was[I] - Eye.Eye).Unit(Eye.Forward).Dot((Is[I] - Eye.Eye).Unit(Eye.Forward)));
			}
			const std::string Say = Said("%.0f m under the ground, then %.0f", CutWas, CutIs);
			if (Angle < 10.0)
			{
				Check("from a man's height the haze lies as it did", Before == After && Before > 0 && Moved == 0, Say);
			}
			else
			{
				Check("from above the haze is whole, the same picture nearer the eye", Before == After && CutWas > 100.0 && CutIs * 20.0 < CutWas && Aside < 1e-9, Say);
			}
		}
	}

	void CheckSwitch(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit;
		Begin(Kit, Recipe);
		const Battle::View Eye = Looking(Vec(0.0, -120.0, 10.0), Vec(0.0, 0.0, 8.0));
		const auto After = [&](double Now)
		{
			Kit.Shell(Now, On(0.0, 0.0), "how105", "earth");
			Kit.Draw(Now, Eye);
			return Kit.Draw(Now + 0.5, Eye);
		};
		const int Plain = After(0.0);
		const bool bTold = !Kit.Films().empty();
		Kit.SetFilmBursts(true);
		const int Filmed = After(100.0);
		const size_t Shows = Bursts(Kit, Filmed).size();
		Kit.SetFilmBursts(false);
		Kit.Draw(100.6, Eye);
		const bool bTells = !Kit.Films().empty();
		const int Again = After(200.0);
		Check("switched on and off in a fight: the next shell bursts the other way", !bTold && Shows == 1 && !bTells && Filmed * 3 < Plain && Again > Filmed * 3, Said("%.0f pieces, then %.0f", Plain, Filmed) + Said(", then %.0f%.0s", Again, 0.0));
	}
}
#endif

int main(int Count, char** Words)
{
	FxLamps::JsonRecipe Recipe;
	if (Count < 2 || !ReadRecipe(Words[1], Recipe))
	{
		std::printf("usage: land_burst_test <battle-fx.json>\n");
		return 2;
	}
	PrintPlainSum(Recipe);
#ifndef LAND_BURST_BEFORE
	CheckPictures();
	for (const Row& Of : {
		Row{ "grenade", 3.0, 4.0, 5.0, 14.0 }, Row{ "light", 5.0, 7.0, 7.0, 19.0 }, Row{ "mortar", 10.0, 12.0, 10.0, 24.0 }, Row{ "gun75", 15.0, 19.0, 15.0, 36.0 },
		Row{ "how105", 20.0, 25.0, 20.0, 48.0 }, Row{ "how150", 28.0, 35.0, 25.0, 60.0 }, Row{ "bomb250", 45.0, 60.0, 30.0, 72.0 }, Row{ "bomb500", 60.0, 80.0, 40.0, 80.0 } })
	{
		CheckRow(Recipe, Of);
	}
	CheckOthers(Recipe);
	CheckBarrage(Recipe);
	CheckAlike(Recipe);
	CheckLens(Recipe);
	CheckFromAbove(Recipe);
	CheckSwitch(Recipe);
	std::printf("land_burst_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
#else
	return 0;
#endif
}
