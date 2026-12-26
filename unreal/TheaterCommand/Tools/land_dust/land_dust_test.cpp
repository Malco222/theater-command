// The dust behind a land battle's vehicles as a film shows it (release 2, the row filmdust: Content/Effects/battle-fx-land-dust.json
// over the recipe; TheaterFxCore's RollDust), with the game's own recipe and the kit's own code, no engine. Run by run.sh.
//
//   - without the overlay every frame is as it was before the row, to the byte (run.sh holds the printed sum to golden-off.txt);
//   - with it, but without the filmed fires (the row landfire off), every frame is that same frame;
//   - guns, fires and smoke screens are as they were, to the byte, and so is a shell's burst but for the low dust it drives out;
//   - that low dust too (burst.shock_ring.skirt.film) is no more pieces and no wider, stays low and on the ground, glows nowhere
//     (within 2 in 100 of the whole burst) and does not pop; where the ground is wet and sprays, nothing of a burst changes;
//   - on every dusty ground most of a trail is pieces of the filmed smoke and the rest a thin haze; hardly a piece more than before;
//   - all of it together covers no more of the picture than before, so it is no dearer to draw;
//   - it goes as far and hangs as long as before, it stands on the ground wherever the wind takes it, and it still hides what
//     drives behind it;
//   - behind a truck at a man's pace there is a veil, whole billows only as she gets under way;
//   - nothing in it glows, and none of it comes or goes from one picture to the next;
//   - a far column's trails, thinned to fewer and longer puffs, mostly stay as they were;
//   - every number is a number.
//
//     land_dust_test <battle-fx.json> <battle-fx-land-dust.json>
//     (built with LAND_DUST_BEFORE: the sum only, against a kit older than the row)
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

	/** Rolling ground: rises and dips a few metres every hundred. */
	double Ground(void*, double X, double Y)
	{
		return 2.5 * std::sin(0.05 * X) + 1.5 * std::cos(0.06 * Y);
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

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, const Vec& Wind, bool bFilm = true)
	{
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetLandGrade(true);
		Kit.SetSoftContact(0.1);
		Kit.SetWind(Wind);
		Kit.SetFilmFires(bFilm, false);
		Kit.SetFilmBursts(bFilm);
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

	/** Two minutes of a fight, its vehicles (bTrails) and all that the row must leave alone (bRest): the frames they make. */
	Sum Fight(const FxLamps::JsonRecipe& Recipe, bool bTrails, bool bRest, bool bFilm)
	{
		Sum All;
		Battle Kit;
		Begin(Kit, Recipe, Vec(2.6, 1.2, 0.0), bFilm);
		const char* Grounds[] = { "sand", "earth", "town", "woods", "snow", "mud" };
		for (int Frame = 0; Frame < 720; ++Frame)
		{
			const double Now = Frame / 6.0;
			for (int K = 0; bTrails && K < 24; ++K)
			{
				const double Pace = 2.0 + 0.5 * K;
				const Vec At = On(-120.0 + Pace * Now, -60.0 + 12.0 * K);
				Kit.VehicleDust(Now, K, At, Vec(Pace, 0.0, 0.0), Grounds[K % 6], K % 2 == 0);
			}
			if (bRest && Frame == 0) Kit.Burn(Now, On(60.0, 20.0, 1.0), 2.6, 100.0, 1);
			if (bRest && Frame == 20) Kit.Screen(Now, On(-30.0, 10.0), 24.0, 40.0, "canister", -1);
			if (bRest && Frame % 60 == 40) Kit.Shell(Now, On(40.0 - 0.1 * Frame, 30.0), "gun105", "sand", false);
			All.Frame(Kit, Now, Frame % 2 ? Looking(Vec(-160.0, -100.0, 8.0), Vec(0.0, 0.0, 6.0)) : Looking(Vec(-30.0, -40.0, 5.0), Vec(0.0, 0.0, 3.0)));
		}
		return All;
	}
}

#ifndef LAND_DUST_BEFORE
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

	/** What the trail of one vehicle, or of a column of them, comes to. */
	struct Trail
	{
		int Most = 0;
		long Pieces = 0, Filmed = 0;
		double Covers = 0.0;                     // (the area of all its pieces on the picture, a frame)
		double Thick = 0.0;                      // (how much of what is behind a piece it hides, in the mean over all of them)
		double Hides = 0.0;                      // (how much of a tank twelve metres behind the first one is hidden)
		double Far = 0.0, High = 0.0;            // (its last piece's way behind the vehicle; the highest point of what shows)
		double Floats = 0.0, Sinks = 0.0;        // (how high its pieces' feet stand over the ground, in the mean; and the most one reaches under it)
		double Glows = 0.0;                      // (the most a piece is told to glow)
		double Leap = 0.0;                       // (the most that all it shows changes in a frame, a share of its peak)
		bool bGone = false;
	};

	Trail Drive(const FxLamps::JsonRecipe& Recipe, const char* On_, double Pace, const Vec& Wind, bool bTracked, double EyeAway = 60.0)
	{
		Battle Kit;
		Begin(Kit, Recipe, Wind);
		Trail Is;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		constexpr double Rate = 24.0, For = 30.0;
		double Last = 0.0, Peak = 0.0, Told_ = 0.0;
		int Whole = 0;
		for (int F = 0; F < static_cast<int>(Rate * (For + 16.0)); ++F)
		{
			const double T = F / Rate;
			const Vec At = On(Pace * std::min(T, For) - 100.0, 0.0);
			if (T <= For) Kit.VehicleDust(T, 2, At, Vec(Pace, 0.0, 0.0), On_, bTracked);
			const Vec Eye_ = Vec(At.X, -EyeAway, At.Z + 2.5);
			const Battle::View Eye = Looking(Eye_, Vec(At.X - 12.0, 0.0, At.Z + 2.0));
			const int Laid = std::max(Kit.Draw(T, Eye), 0);
			Is.Most = std::max(Is.Most, Laid);
			Is.Pieces += Laid;
			double Shows = 0.0, Clear = 1.0;
			const Vec Behind = On(At.X - 12.0, 0.0, 1.4);
			for (size_t I = 0; I < static_cast<size_t>(Laid); ++I)
			{
				const Vec* P = &Kit.Points()[I * Each];
				const uint8_t* C = &Kit.Colours()[I * Each * 4];
				const float* Told = Kit.Films().size() >= (I + 1) * Battle::FilmTold ? &Kit.Films()[I * Battle::FilmTold] : nullptr;
				const bool bFilm = Told && Told[0] == 2.0f;
				Is.Filmed += bFilm ? 1 : 0;
				Vec Mid;
				double Share = 0.0, LowAt = 1e9, HighAt = -1e9, Least = 1e9, Most = -1e9;
				for (size_t K = 0; K < Each; ++K)
				{
					bNumbers = bNumbers && std::isfinite(P[K].X) && std::isfinite(P[K].Y) && std::isfinite(P[K].Z);
					Mid = Mid + P[K] * (1.0 / static_cast<double>(Each));
					Share = std::max(Share, C[K * 4 + 3] / 255.0);
					LowAt = std::min(LowAt, P[K].Z);
					HighAt = std::max(HighAt, P[K].Z);
					const double Across = (P[K] - Eye.Eye).Dot(Eye.Right);
					Least = std::min(Least, Across);
					Most = std::max(Most, Across);
				}
				if (bFilm) Share *= std::clamp(1.0 - static_cast<double>(Told[4]), 0.0, 1.0); // (a filmed piece goes by being eaten away)
				const double Away = std::max((Mid - Eye.Eye).Dot(Eye.Forward), 1.0), Px = Eye.PixelsPerRadian / Away;
				// (a filmed piece is its whole square, a soft one the round that its rim draws)
				const double Area = (Most - Least) * (HighAt - LowAt) * (bFilm ? 1.0 : 0.785) * Px * Px;
				Is.Covers += Area;
				Shows += Share * Area;
				if (Share > 0.08)
				{
					Is.Far = std::max(Is.Far, At.X - Mid.X);
					Is.High = std::max(Is.High, HighAt - Ground(nullptr, Mid.X, Mid.Y));
				}
				// (the smoke fills the middle three quarters of its picture)
				const double Foot = LowAt + (bFilm ? 0.125 : 0.0) * (HighAt - LowAt) - Ground(nullptr, Mid.X, Mid.Y);
				Is.Floats += std::max(Foot, 0.0) * Share * Area;
				Is.Sinks = std::max(Is.Sinks, -Foot);
				Told_ += Share * Area;
				if (bFilm)
				{
					Is.Glows = std::max(Is.Glows, static_cast<double>(Told[5]));
				}
				const double Hx = 0.375 * (Most - Least), Hz = 0.375 * (HighAt - LowAt);
				const double Dx = (Mid - Behind).Dot(Eye.Right) / std::max(Hx, 0.01), Dz = (Mid.Z - Behind.Z) / std::max(Hz, 0.01);
				if ((Mid - Eye.Eye).Dot(Eye.Forward) < (Behind - Eye.Eye).Dot(Eye.Forward) + 3.0 && Dx * Dx + Dz * Dz < 1.0) Clear *= 1.0 - Share * (1.0 - (Dx * Dx + Dz * Dz));
			}
			Peak = std::max(Peak, Shows);
			if (T > 2.0) Is.Leap = std::max(Is.Leap, std::fabs(Last - Shows) / std::max(Peak, 1.0));
			Last = Shows;
			if (T > 12.0 && T < For)
			{
				++Whole;
				Is.Hides += 1.0 - Clear;
			}
			Is.bGone = Laid == 0;
		}
		Is.Thick = Told_ / std::max(Is.Covers, 1.0);
		Is.Hides /= std::max(Whole, 1);
		Is.Floats /= std::max(Told_, 1.0);
		return Is;
	}

	void CheckTrails(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		struct Air { const char* Name; Vec Wind; };
		for (const Air& A : { Air{ "still air", Vec() }, Air{ "a breeze", Vec(2.6, 1.2, 0.0) }, Air{ "a strong wind", Vec(-7.0, 4.0, 0.0) } })
		{
			for (const char* On_ : { "sand", "earth", "town", "woods" })
			{
				for (const double Pace : { 3.0, 11.0 })
				{
					const std::string Name = std::string(On_) + ", " + A.Name + Said(", %.0f m/s", Pace);
					const Trail Was = Drive(Plain, On_, Pace, A.Wind, true), Is = Drive(Laid, On_, Pace, A.Wind, true);
					const double Share = static_cast<double>(Is.Filmed) / static_cast<double>(std::max(Is.Pieces, 1L));
					std::printf("  %s: %ld pieces (before %ld), %.0f %% filmed, covers %.2f of what it did, hides %.2f (%.2f), %.0f m long (%.0f), %.1f m high (%.1f), feet %.2f m over the ground (%.2f) and at most %.2f m under it (%.2f), leaps %.3f (%.3f)\n",
						Name.c_str(), Is.Pieces, Was.Pieces, 100.0 * Share, Is.Covers / std::max(Was.Covers, 1.0), Is.Hides, Was.Hides, Is.Far, Was.Far, Is.High, Was.High, Is.Floats, Was.Floats, Is.Sinks, Was.Sinks, Is.Leap, Was.Leap);
					Check(Name + ": most of it is filmed, the rest haze", Share > 0.5 && Share < 0.9 && Was.Filmed == 0);
					Check(Name + ": hardly a piece more", 100L * Is.Most <= 103L * Was.Most + 100L && 100L * Is.Pieces <= 103L * Was.Pieces);
					Check(Name + ": no dearer to draw", Is.Covers <= 1.0 * Was.Covers);
					Check(Name + ": as long as it was", Is.Far > 0.75 * Was.Far && Is.Far < 1.25 * Was.Far + 1.0);
					Check(Name + ": no higher", Is.High < 1.15 * Was.High + 0.5);
					Check(Name + ": it stands on the ground", Is.Floats < Was.Floats + 0.3 && Is.Sinks < std::max(2.0, Was.Sinks));
					Check(Name + ": nothing glows", Is.Glows <= 0.001);
					Check(Name + ": it comes and goes softly", Is.Leap < std::max(0.03, 1.5 * Was.Leap) && Is.bGone);
				}
			}
		}
		const Trail Was = Drive(Plain, "sand", 9.0, Vec(2.6, 1.2, 0.0), true), Is = Drive(Laid, "sand", 9.0, Vec(2.6, 1.2, 0.0), true);
		Check("a tank's trail on sand still hides much of what follows it", Is.Hides > 0.6 * Was.Hides, Said("%.2f, before %.2f", Is.Hides, Was.Hides));
		// (a lorry at a man's pace lifts a veil: its two or three billows, whole, lay on the desert like pillows)
		double Slower = 0.0;
		bool bRises = true;
		std::string Each;
		for (const double Pace : { 1.3, 1.9, 3.0, 4.5, 6.5 })
		{
			const double Now = Drive(Laid, "sand", Pace, Vec(2.6, 1.2, 0.0), false).Thick;
			bRises &= Now > 0.93 * Slower;
			Slower = Now;
			Each += Said(" %.2f at %.1f m/s", Now, Pace);
		}
		const double Slow = Drive(Laid, "sand", 1.9, Vec(2.6, 1.2, 0.0), false).Thick, Quick = Drive(Laid, "sand", 6.5, Vec(2.6, 1.2, 0.0), false).Thick;
		Check("behind a truck that crawls there is a veil, behind a quick one whole billows", Slow < 0.7 * Quick && Slow > 0.35 * Quick, Each);
		Check("and it thickens with her pace, without a jump", bRises);
	}

	/** What one shell on open ground comes to, all its pieces and those of its low dust that are filmed. */
	struct Blow
	{
		uint64_t Is = 0;
		long Pieces = 0, Rolled = 0;
		double Covers = 0.0, High = 0.0, Sinks = 0.0, Glows = 0.0, Leap = 0.0;
	};

	Blow Burst(const FxLamps::JsonRecipe& Recipe, const char* Size, const char* On_, const Vec& Wind, double EyeAway)
	{
		Battle Kit;
		Begin(Kit, Recipe, Wind);
		Blow Is;
		Sum All;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		const Vec At = On(10.0, 5.0);
		const Battle::View Eye = Looking(On(10.0, 5.0 - EyeAway, 2.5), At + Vec(0.0, 0.0, 3.0));
		constexpr double Rate = 24.0;
		double Last = 0.0, Peak = 0.0;
		Kit.Shell(0.0, At, Size, On_, false);
		for (int F = 0; F < static_cast<int>(Rate * 14.0); ++F)
		{
			const double T = F / Rate;
			All.Frame(Kit, T, Eye);
			const int Laid = std::max(Kit.Draw(T, Eye), 0);
			Is.Pieces += Laid;
			double Shows = 0.0;
			for (size_t I = 0; I < static_cast<size_t>(Laid); ++I)
			{
				const Vec* P = &Kit.Points()[I * Each];
				const uint8_t* C = &Kit.Colours()[I * Each * 4];
				const float* Told = Kit.Films().size() >= (I + 1) * Battle::FilmTold ? &Kit.Films()[I * Battle::FilmTold] : nullptr;
				const bool bFilm = Told && Told[0] == 2.0f, bAnyFilm = Told && Told[0] > 0.0f;
				Vec Mid;
				double Share = 0.0, LowAt = 1e9, HighAt = -1e9, Least = 1e9, Most = -1e9;
				for (size_t K = 0; K < Each; ++K)
				{
					bNumbers = bNumbers && std::isfinite(P[K].X) && std::isfinite(P[K].Y) && std::isfinite(P[K].Z);
					Mid = Mid + P[K] * (1.0 / static_cast<double>(Each));
					Share = std::max(Share, C[K * 4 + 3] / 255.0);
					LowAt = std::min(LowAt, P[K].Z);
					HighAt = std::max(HighAt, P[K].Z);
					const double Across = (P[K] - Eye.Eye).Dot(Eye.Right);
					Least = std::min(Least, Across);
					Most = std::max(Most, Across);
				}
				const double Px = Eye.PixelsPerRadian / std::max((Mid - Eye.Eye).Dot(Eye.Forward), 1.0);
				const double Area = (Most - Least) * (HighAt - LowAt) * (bAnyFilm ? 1.0 : 0.785) * Px * Px;
				Is.Covers += Area;
				if (!bFilm) continue;
				Share *= std::clamp(1.0 - static_cast<double>(Told[4]), 0.0, 1.0);
				++Is.Rolled;
				Is.Glows = std::max(Is.Glows, static_cast<double>(Told[5]));
				Shows += Share * Area;
				// (the smoke fills the middle three quarters of its picture)
				const double Under = Ground(nullptr, Mid.X, Mid.Y), Rim = 0.125 * (HighAt - LowAt);
				if (Share > 0.08)
				{
					Is.High = std::max(Is.High, HighAt - Rim - Under);
					Is.Sinks = std::max(Is.Sinks, Under - LowAt - Rim);
				}
			}
			Peak = std::max(Peak, Shows);
			if (T > 0.3) Is.Leap = std::max(Is.Leap, std::fabs(Last - Shows) / std::max(Peak, 1.0));
			Last = Shows;
		}
		Is.Is = All.Is;
		return Is;
	}

	void CheckShells(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		struct Round { const char* Size; double Low; }; // (a bigger shell drives out a bigger front: how high its low dust may stand, metres)
		for (const Round& Each : { Round{ "mortar", 2.4 }, Round{ "how105", 6.0 }, Round{ "how150", 7.5 } })
		{
			const char* Size = Each.Size;
			for (const char* On_ : { "sand", "earth", "snow" })
			{
				for (const double Away : { 45.0, 160.0 })
				{
					const Vec Wind = Away < 100.0 ? Vec(2.6, 1.2, 0.0) : Vec();
					const std::string Name = std::string(Size) + " on " + On_ + Said(", from %.0f m", Away);
					const Blow Was = Burst(Plain, Size, On_, Wind, Away), Is = Burst(Laid, Size, On_, Wind, Away);
					std::printf("  %s: %ld pieces (before %ld), %ld of them low filmed dust (%ld), covers %.3f of what it did, %.1f m high, at most %.2f m under the ground, leaps %.3f\n",
						Name.c_str(), Is.Pieces, Was.Pieces, Is.Rolled, Was.Rolled, Is.Covers / std::max(Was.Covers, 1.0), Is.High, Is.Sinks, Is.Leap);
					Check(Name + ": its low dust is filmed", Is.Rolled > 0 && Was.Rolled == 0);
					Check(Name + ": not a piece more", 100L * Is.Pieces <= 101L * Was.Pieces);
					Check(Name + ": hardly dearer to draw", Is.Covers <= 1.02 * Was.Covers);
					Check(Name + ": it stays low and on the ground", Is.High < Each.Low && Is.Sinks < 2.0);
					Check(Name + ": nothing in it glows", Is.Glows <= 0.001);
					Check(Name + ": it comes and goes softly", Is.Leap < 0.12);
				}
			}
		}
		// (ground that sprays, grounds.<ground>.wet: its low ring is no dust)
		FxLamps::JsonRecipe Wet = Plain, WetLaid = Laid;
		Wet.Numbers["grounds.mud.wet.on"] = WetLaid.Numbers["grounds.mud.wet.on"] = 1.0;
		Check("where the ground sprays a burst is the same to the byte", Burst(Wet, "how105", "mud", Vec(), 45.0).Is == Burst(WetLaid, "how105", "mud", Vec(), 45.0).Is);
	}

	/** Dust lies along the ground whichever way the wind blows: turned the wind's way as smoke is, it was stood on its end by a wind that blew away from the eye. */
	void CheckLies(const FxLamps::JsonRecipe& Laid)
	{
		double Tallest = 0.0;
		long Seen = 0;
		for (int From = 0; From < 8; ++From)
		{
			Battle Kit;
			Begin(Kit, Laid, Vec(3.0 * std::cos(From * 0.785398), 3.0 * std::sin(From * 0.785398), 0.0));
			const size_t Each = static_cast<size_t>(Kit.PerPuff());
			for (int F = 0; F < 24 * 20; ++F)
			{
				const double T = F / 24.0;
				const Vec At = On(3.0 * T - 30.0, 0.0);
				Kit.VehicleDust(T, 2, At, Vec(3.0, 0.0, 0.0), "earth", false);
				const Battle::View Eye = Looking(At + Vec(-14.0, 5.0, 5.0), At);
				const int Pieces = std::max(Kit.Draw(T, Eye), 0);
				for (size_t I = 0; I < static_cast<size_t>(Pieces); ++I)
				{
					if (Kit.Films()[I * Battle::FilmTold] != 2.0f) continue;
					double Side[2] = { 1e9, -1e9 }, High[2] = { 1e9, -1e9 };
					for (size_t K = 0; K < Each; ++K)
					{
						const Vec P = Kit.Points()[I * Each + K] - Eye.Eye;
						Side[0] = std::min(Side[0], P.Dot(Eye.Right));
						Side[1] = std::max(Side[1], P.Dot(Eye.Right));
						High[0] = std::min(High[0], P.Dot(Eye.Up));
						High[1] = std::max(High[1], P.Dot(Eye.Up));
					}
					Tallest = std::max(Tallest, (High[1] - High[0]) / std::max(Side[1] - Side[0], 1e-3));
					++Seen;
				}
			}
		}
		std::printf("  a slow truck seen from behind, the wind from eight sides: %ld filmed pieces, the tallest %.2f times as high as wide\n", Seen, Tallest);
		Check("a piece of dust is never stood on its end by the wind", Seen > 1000 && Tallest < 1.1);
	}

	/** What the scene says of the soil (Battle::SetSoil): its colour, or nothing. */
	struct Soil
	{
		double R = 0.0, G = 0.0, B = 0.0;
		bool bSays = true;
		long Asked = 0;
	};

	/** Its frames, one tank's trail on earth over such a soil; and the mean colour of what they show. */
	struct Shown
	{
		std::vector<Vec> At;
		std::vector<uint8_t> Ink;
		double Red = 0.0, Green = 0.0, Blue = 0.0;
	};
	Shown OnSoil(const FxLamps::JsonRecipe& Recipe, Soil* Lies)
	{
		Shown All;
		Battle Kit;
		Begin(Kit, Recipe, Vec(2.6, 1.2, 0.0));
		if (Lies)
		{
			Kit.SetSoil([](void* Context, double, double, double& R, double& G, double& B)
				{
					Soil& Is = *static_cast<Soil*>(Context);
					++Is.Asked;
					R = Is.R;
					G = Is.G;
					B = Is.B;
					return Is.bSays;
				}, Lies);
		}
		double Weight = 0.0;
		for (int F = 0; F < 120; ++F)
		{
			const double T = F / 6.0;
			Kit.VehicleDust(T, 2, On(8.0 * T, 0.0), Vec(8.0, 0.0, 0.0), "earth", true);
			const size_t Points = static_cast<size_t>(std::max(Kit.Draw(T, Looking(Vec(8.0 * T, -60.0, 4.0), Vec(8.0 * T - 12.0, 0.0, 2.0))), 0)) * static_cast<size_t>(Kit.PerPuff());
			All.At.insert(All.At.end(), Kit.Points().data(), Kit.Points().data() + Points);
			All.Ink.insert(All.Ink.end(), Kit.Colours().data(), Kit.Colours().data() + Points * 4);
			for (size_t I = 0; I < Points; ++I)
			{
				const uint8_t* C = &Kit.Colours()[I * 4];
				All.Red += C[0] * C[3];
				All.Green += C[1] * C[3];
				All.Blue += C[2] * C[3];
				Weight += C[3];
			}
		}
		for (double* C : { &All.Red, &All.Green, &All.Blue }) *C /= std::max(Weight, 1.0);
		return All;
	}

	/** The dust leans to the soil it rose from (dust.vehicles.film.soil): Formosa's red clay road gave gray dust. */
	void CheckSoil(const FxLamps::JsonRecipe& Laid)
	{
		const Shown Never = OnSoil(Laid, nullptr);
		Soil None{ 102.0, 65.0, 43.0, false }, Grey{ 84.0, 76.0, 60.0 }, Grassy{ 86.0, 91.0, 52.0 }, Straw{ 110.0, 102.0, 62.0 }, Broken{ std::nan(""), 65.0, 43.0 }, Black{ 0.0, 0.0, 0.0 };
		bool bAsIs = true;
		for (Soil* One : { &None, &Grey, &Grassy, &Straw, &Broken, &Black }) bAsIs = bAsIs && OnSoil(Laid, One).Ink == Never.Ink && One->Asked > 0;
		Check("covered, gray, grassy or straw-coloured soil leaves the dust as it was, to the byte", bAsIs);
		Soil Clay{ 102.0, 65.0, 43.0 }, Brown{ 106.0, 84.0, 62.0 };
		const Shown Red = OnSoil(Laid, &Clay), Part = OnSoil(Laid, &Brown);
		bool bPlaces = Red.At.size() == Never.At.size();
		for (size_t I = 0; bPlaces && I < Red.At.size(); ++I) bPlaces = Red.At[I].X == Never.At[I].X && Red.At[I].Z == Never.At[I].Z && Red.Ink[I * 4 + 3] == Never.Ink[I * 4 + 3];
		Check("over red clay every piece stands where it stood, as thick as it was", bPlaces && Never.At.size() > 1000);
		const auto Of = [](const Shown& S) { return S.Red / S.Green; };
		const auto Light = [](const Shown& S) { return 0.3 * S.Red + 0.59 * S.Green + 0.11 * S.Blue; };
		Check("and is red, a brown soil's less so", Of(Red) > 1.1 * Of(Never) && Of(Part) > Of(Never) && Of(Part) < 0.95 * Of(Red), Said("red to green %.3f, before %.3f", Of(Red), Of(Never)) + Said(", over brown %.3f", Of(Part)));
		Check("no darker or lighter to speak of", std::fabs(Light(Red) / Light(Never) - 1.0) < 0.08, Said("%.2f times", Light(Red) / Light(Never)));
		Check("and duller than what is taken for fire", 1.0 - Red.Blue / Red.Red < 0.38, Said("a colour of %.2f", 1.0 - Red.Blue / Red.Red));
		Check("the soil is asked once a puff, not a frame", Clay.Asked > 20 && Clay.Asked < 100, Said("%.0f times in 120 frames", static_cast<double>(Clay.Asked)));
	}

	/** A great column far off fills its room, so its trails are thinned: those keep their soft puffs. */
	void CheckFar(const FxLamps::JsonRecipe& Laid)
	{
		Battle Kit;
		Begin(Kit, Laid, Vec(2.6, 1.2, 0.0));
		long Near = 0, NearFilmed = 0, Far = 0, FarFilmed = 0;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (int F = 0; F < 240; ++F)
		{
			const double T = F / 6.0;
			for (int K = 0; K < 240; ++K) Kit.VehicleDust(T, K, On(8.0 * T, (K < 12 ? 40.0 : 800.0) + 9.0 * (K % 60)), Vec(8.0, 0.0, 0.0), "sand", true);
			const Battle::View Eye = Looking(Vec(150.0, -60.0, 20.0), Vec(150.0, 400.0, 0.0));
			const int Pieces = std::max(Kit.Draw(T, Eye), 0);
			if (T < 25.0) continue;
			for (size_t I = 0; I < static_cast<size_t>(Pieces); ++I)
			{
				const bool bFilm = Kit.Films()[I * Battle::FilmTold] == 2.0f, bNear = Kit.Points()[I * Each].Y < 300.0;
				(bNear ? Near : Far) += 1;
				(bNear ? NearFilmed : FarFilmed) += bFilm ? 1 : 0;
			}
		}
		std::printf("  a column of 240: near %ld pieces, %ld filmed; far %ld, %ld filmed\n", Near, NearFilmed, Far, FarFilmed);
		Check("near, the trails are filmed", NearFilmed > Near / 2);
		Check("far and thinned, most of them are soft and long as before", Far > 0 && FarFilmed < Far / 5);
	}
}
#endif

int main(int Count, char** Args)
{
	FxLamps::JsonRecipe Plain;
	if (Count < 2 || !ReadRecipe(Args[1], Plain))
	{
		std::printf("land_dust_test <battle-fx.json> <battle-fx-land-dust.json>\n");
		return 2;
	}
	const Sum Off = Fight(Plain, true, true, true);
	std::printf("without the overlay: %ld pieces laid in 720 frames, sum %016llx\n", Off.Laid, static_cast<unsigned long long>(Off.Is));
#ifndef LAND_DUST_BEFORE
	FxLamps::JsonRecipe Laid = Plain;
	if (Count < 3 || !ReadRecipe(Args[2], Laid))
	{
		return 2;
	}
	const Sum Rest = Fight(Plain, false, true, true), With = Fight(Laid, false, true, true), On_ = Fight(Laid, true, true, true);
	FxLamps::JsonRecipe NoLow = Laid;
	NoLow.Numbers["burst.shock_ring.skirt.film.on"] = 0.0;
	const Sum Bare = Fight(NoLow, false, true, true);
	Check("but for the shells' low dust all else is the same to the byte with it", Rest.Is == Bare.Is && Rest.Laid == Bare.Laid && Rest.Laid > 0);
	Check("and that low dust is not", Rest.Is != With.Is);
	Check("and the vehicles' dust is not", On_.Is != Off.Is);
	const Sum Soft = Fight(Plain, true, true, false), SoftWith = Fight(Laid, true, true, false);
	Check("without the filmed fires it changes nothing", Soft.Is == SoftWith.Is && Soft.Laid == SoftWith.Laid);
	CheckTrails(Plain, Laid);
	CheckFar(Laid);
	CheckSoil(Laid);
	CheckLies(Laid);
	CheckShells(Plain, Laid);
	Check("every number is a number", bNumbers);
	std::printf("land dust: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
#else
	return 0;
#endif
}
