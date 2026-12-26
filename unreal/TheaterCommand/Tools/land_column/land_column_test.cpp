// The black smoke of a burnt-out tank or lorry, seen from afar (release 2, the row tanksmoke:
// Content/Effects/battle-fx-land-column.json over the recipe; TheaterFxCore's RollColumn), with the game's own recipe and the
// kit's own code, no engine. Run by run.sh.
//
//   - without the overlay every frame is as it was before the row, to the byte (run.sh holds the printed sum to golden-off.txt);
//   - with it the column winds: at one height its middle swings to and fro across the wind, where it stood still;
//   - it hangs together over the 300 m next to the fire in still air and in a breeze, over 200 m in a strong wind;
//   - it has no flat top: its far end is much thinner than its middle, and part of it lives on down the wind;
//   - it is darker at every height; it costs hardly more pieces; and it is seen from the far end of the field;
//   - every other fire (a ship's on the sea, a big one on land, a small one without a column) is as it was, to the byte;
//   - every number is a number.
//
//     land_column_test <battle-fx.json> <battle-fx-land-column.json>
//     (built with LAND_COLUMN_BEFORE: the sum only, against a kit older than the row)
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

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, const Vec& Wind, bool bLand = true)
	{
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetLandGrade(bLand);
		Kit.SetSoftContact(0.1);
		Kit.SetWind(Wind);
		Kit.SetFilmFires(bLand, false);
		Kit.SetFilmBursts(bLand);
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

	/** The fires the row must leave alone (bTanks: and those it changes): the frames they make. */
	Sum Fires(const FxLamps::JsonRecipe& Recipe, bool bTanks)
	{
		Sum All;
		for (const bool bLand : { true, false })
		{
			Battle Kit;
			Begin(Kit, Recipe, Vec(2.6, 1.2, 0.0), bLand);
			for (int Frame = 0; Frame < 900; ++Frame)
			{
				const double Now = Frame / 6.0;
				if (Frame == 0) Kit.Burn(Now, On(0.0, 0.0, 1.0), 12.0, 100.0, 1); // (a house's, or a ship's)
				if (Frame == 6) Kit.Burn(Now, On(60.0, 20.0, 1.0), 0.8, 60.0, 2);
				if (Frame == 30) Kit.Burn(Now, On(-80.0, 30.0, 1.0), 2.6, 12.0, 3); // (too short for a column)
				if (Frame == 60 && !bLand) Kit.Burn(Now, On(90.0, -40.0, 1.0), 14.0, 80.0, 4, true);
				if (bTanks && bLand && Frame == 12) Kit.Burn(Now, On(-40.0, -30.0, 1.6), 2.6, 90.0, 5);
				if (bTanks && bLand && Frame == 90) Kit.Burn(Now, On(-37.0, -28.0, 1.6), 1.8, 60.0, 6); // (joins it)
				if (bTanks && bLand && Frame == 120) Kit.Burn(Now, On(120.0, 60.0, 1.6), 3.4, 50.0, 7);
				All.Frame(Kit, Now, Frame % 2 ? Looking(Vec(-260.0, -200.0, 8.0), Vec(0.0, 0.0, 40.0)) : Looking(Vec(-60.0, -80.0, 3.0), Vec(-40.0, -30.0, 6.0)));
			}
		}
		return All;
	}
}

#ifndef LAND_COLUMN_BEFORE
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

	/** One piece of the filmed smoke as it was laid: where, how wide and long in metres, how much of it shows, how bright. */
	struct Piece
	{
		Vec Mid;
		double Reach = 0.0, Area = 0.0, Shows = 0.0, Bright = 0.0;
	};

	bool bNumbers = true;

	std::vector<Piece> Smoke(Battle& Kit, double Now, const Battle::View& Eye)
	{
		std::vector<Piece> All;
		const int Puffs = Kit.Draw(Now, Eye);
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(std::max(Puffs, 0)); ++I)
		{
			if (Kit.Films().size() < (I + 1) * Battle::FilmTold || Kit.Films()[I * Battle::FilmTold] != 2.0f)
			{
				continue;
			}
			const float Picture = Kit.Films()[I * Battle::FilmTold + 1];
			bNumbers = bNumbers && Picture >= 0.0f && Picture < 2.0f * Battle::FilmFrames;
			const Vec* P = &Kit.Points()[I * Each];
			const uint8_t* C = &Kit.Colours()[I * Each * 4];
			Piece S;
			double Least[2] = { 1e9, 1e9 }, Most[2] = { -1e9, -1e9 };
			for (size_t K = 0; K < Each; ++K)
			{
				bNumbers = bNumbers && std::isfinite(P[K].X) && std::isfinite(P[K].Y) && std::isfinite(P[K].Z);
				S.Mid = S.Mid + P[K] * (1.0 / static_cast<double>(Each));
				const double On2[2] = { P[K].Dot(Eye.Right), P[K].Dot(Eye.Up) };
				for (int A = 0; A < 2; ++A)
				{
					Least[A] = std::min(Least[A], On2[A]);
					Most[A] = std::max(Most[A], On2[A]);
				}
			}
			const double Wide = Most[0] - Least[0], Tall = Most[1] - Least[1];
			S.Reach = 0.25 * (Wide + Tall);
			S.Area = Wide * Tall;
			S.Shows = C[3] / 255.0;
			S.Bright = (C[0] + C[1] + C[2]) / 3.0;
			All.push_back(S);
		}
		return All;
	}

	/** How much of the smoke within Near metres of the fire hangs together with the piece nearest to it, a share of what shows
	 *  there (farther off the wind may tear it, as it does: 300 m, and 200 m in a strong wind). */
	double Whole(const std::vector<Piece>& Every, const Vec& Fire, double Near)
	{
		std::vector<Piece> All;
		for (const Piece& P : Every)
		{
			if ((P.Mid - Fire).Length() < Near) All.push_back(P);
		}
		std::vector<char> Joined(All.size(), 0);
		std::vector<size_t> Next;
		double Least = 1e18, Total = 0.0, Held = 0.0;
		size_t First = 0;
		for (size_t I = 0; I < All.size(); ++I)
		{
			Total += All[I].Shows * All[I].Area;
			if ((All[I].Mid - Fire).Length() < Least)
			{
				Least = (All[I].Mid - Fire).Length();
				First = I;
			}
		}
		if (All.empty()) return 0.0;
		Next.push_back(First);
		Joined[First] = 1;
		while (!Next.empty())
		{
			const size_t At = Next.back();
			Next.pop_back();
			Held += All[At].Shows * All[At].Area;
			for (size_t I = 0; I < All.size(); ++I)
			{
				// (the smoke fills the middle three quarters of its picture)
				if (!Joined[I] && (All[I].Mid - All[At].Mid).Length() < 0.75 * (All[I].Reach + All[At].Reach))
				{
					Joined[I] = 1;
					Next.push_back(I);
				}
			}
		}
		return Held / std::max(Total, 1e-9);
	}

	struct Told
	{
		double Swing = 0.0, LeastWhole = 1.0, EndOverMiddle = 0.0, Farthest = 0.0, Pieces = 0.0;
		double Bright[3] = {}; // (at 10 to 30 m, 30 to 80 m, over 80 m)
		int Most = 0;
	};

	Told Column(const FxLamps::JsonRecipe& Recipe, const Vec& Wind, double Across, double Burns)
	{
		Battle Kit;
		Begin(Kit, Recipe, Wind);
		const Vec Fire = On(0.0, 0.0, 1.6);
		Kit.Burn(0.0, Fire, Across, Burns, 1);
		const Vec Down = Vec(Wind.X, Wind.Y, 0.0).Unit(Vec(1.0, 0.0, 0.0)), Aside(-Down.Y, Down.X, 0.0);
		const Battle::View Eye = Looking(Fire + Aside * -700.0 + Up * 5.0, Fire + Up * 80.0);
		Told Is;
		double Low = 1e9, High = -1e9, Weight[3] = {}, Ends = 0.0, Middles = 0.0;
		int Frames = 0;
		for (int F = 0; F < 4 * static_cast<int>(Burns); ++F)
		{
			const double T = F / 4.0;
			const std::vector<Piece> All = Smoke(Kit, T, Eye);
			Is.Most = std::max(Is.Most, static_cast<int>(All.size()));
			if (T < 100.0 || F % 4 != 0) continue;
			++Frames;
			Is.Pieces += static_cast<double>(All.size());
			Is.LeastWhole = std::min(Is.LeastWhole, Whole(All, Fire, Wind.Length() > 6.0 ? 200.0 : 300.0));
			double At = 0.0, By = 0.0;
			std::vector<std::pair<double, double>> Far; // (by how far from the fire, how much of it shows)
			for (const Piece& P : All)
			{
				const Vec Off = P.Mid - Fire;
				if (std::fabs(Off.Z - 60.0) < 10.0)
				{
					At += Off.Dot(Aside) * P.Shows * P.Area;
					By += P.Shows * P.Area;
				}
				const int Band = Off.Z < 10.0 ? -1 : Off.Z < 30.0 ? 0 : Off.Z < 80.0 ? 1 : 2;
				if (Band >= 0)
				{
					Is.Bright[Band] += P.Bright * P.Shows;
					Weight[Band] += P.Shows;
				}
				Is.Farthest = std::max(Is.Farthest, P.Shows > 0.05 ? Off.Dot(Down) : 0.0);
				Far.push_back({ Off.Length(), P.Shows });
			}
			if (By > 0.0)
			{
				Low = std::min(Low, At / By);
				High = std::max(High, At / By);
			}
			std::sort(Far.begin(), Far.end());
			const size_t Tenth = Far.size() / 10;
			for (size_t I = 0; I < Tenth; ++I)
			{
				Ends += Far[Far.size() - 1 - I].second;
				Middles += Far[Far.size() / 2 + I].second;
			}
		}
		Is.Swing = High - Low;
		Is.Pieces /= std::max(Frames, 1);
		Is.EndOverMiddle = Ends / std::max(Middles, 1e-9);
		for (int B = 0; B < 3; ++B) Is.Bright[B] /= std::max(Weight[B], 1e-9);
		return Is;
	}

	void CheckColumn(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		struct Air { const char* Name; Vec Wind; };
		for (const Air& A : { Air{ "still air", Vec() }, Air{ "a breeze", Vec(2.2, 0.7, 0.0) }, Air{ "a strong wind", Vec(-7.0, 4.0, 0.0) } })
		{
			for (const double Across : { 1.6, 3.2 })
			{
				const std::string Name = std::string(A.Name) + Said(", a fire %.1f m across", Across);
				const Told Was = Column(Plain, A.Wind, Across, 220.0), Is = Column(Laid, A.Wind, Across, 220.0);
				std::printf("  %s: swings %.1f m at 60 m up (before %.1f), hangs together %.3f (%.3f), its end shows %.2f of its middle (%.2f), reaches %.0f m down the wind (%.0f), %.0f pieces (%.0f), at most %d (%d), as bright as %.0f %.0f %.0f (%.0f %.0f %.0f)\n",
					Name.c_str(), Is.Swing, Was.Swing, Is.LeastWhole, Was.LeastWhole, Is.EndOverMiddle, Was.EndOverMiddle, Is.Farthest, Was.Farthest, Is.Pieces, Was.Pieces,
					Is.Most, Was.Most, Is.Bright[0], Is.Bright[1], Is.Bright[2], Was.Bright[0], Was.Bright[1], Was.Bright[2]);
				Check(Name + ": it winds", Is.Swing > (A.Wind.Length() > 1.0 ? 10.0 : 3.0) && Is.Swing > 4.0 * Was.Swing);
				Check(Name + ": it hangs together", Is.LeastWhole > 0.9);
				Check(Name + ": it trails off", Is.EndOverMiddle < 0.5);
				Check(Name + ": hardly more pieces", Is.Most < Was.Most * 12 / 10);
				bool bDarker = true;
				for (int B = 0; B < 3; ++B) bDarker = bDarker && (Was.Bright[B] <= 0.0 || Is.Bright[B] < 0.9 * Was.Bright[B]);
				Check(Name + ": darker at every height", bDarker);
				if (A.Wind.Length() > 1.0) Check(Name + ": goes on down the wind", Is.Farthest > 1.3 * Was.Farthest);
			}
		}
	}

	void CheckFar(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		size_t Seen[2] = { 0, 0 };
		for (int With = 0; With < 2; ++With)
		{
			Battle Kit;
			Begin(Kit, With ? Laid : Plain, Vec(2.2, 0.7, 0.0));
			const Vec Fire = On(0.0, 0.0, 1.6);
			Kit.Burn(0.0, Fire, 2.8, 200.0, 1);
			for (int F = 0; F < 240; ++F) Seen[With] = Smoke(Kit, 0.5 * F, Looking(Fire + Vec(-2600.0, 300.0, 60.0), Fire + Up * 80.0)).size();
		}
		Check("seen from 2,600 m", Seen[1] > 60, Said("%.0f pieces, before %.0f", static_cast<double>(Seen[1]), static_cast<double>(Seen[0])));
	}
}
#endif

int main(int Count, char** Args)
{
	FxLamps::JsonRecipe Plain;
	if (Count < 2 || !ReadRecipe(Args[1], Plain))
	{
		std::printf("land_column_test <battle-fx.json> <battle-fx-land-column.json>\n");
		return 2;
	}
	const Sum Off = Fires(Plain, true);
	std::printf("without the overlay: %ld pieces laid in 1800 frames, sum %016llx\n", Off.Laid, static_cast<unsigned long long>(Off.Is));
#ifndef LAND_COLUMN_BEFORE
	FxLamps::JsonRecipe Laid = Plain;
	if (Count < 3 || !ReadRecipe(Args[2], Laid))
	{
		return 2;
	}
	const Sum Rest = Fires(Plain, false), With = Fires(Laid, false), Tanks = Fires(Laid, true);
	Check("every other fire is the same to the byte with it", Rest.Is == With.Is && Rest.Laid == With.Laid);
	Check("and a tank's is not", Tanks.Is != Off.Is);
	CheckColumn(Plain, Laid);
	CheckFar(Plain, Laid);
	Check("every number is a number, every picture one of the film's", bNumbers);
	std::printf("land column: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
#else
	return 0;
#endif
}
