// What flies off a hit in a land battle (release 2, the row hotscraps: Content/Effects/battle-fx-land-scraps.json over the
// recipe; TheaterFxCore's ScrapLook), with the game's own recipe and the kit's own code, no engine. Run by run.sh.
//
//   - without the overlay every frame is as it was before the row, to the byte (run.sh holds the printed sum to golden-off.txt);
//   - with it the sparks of a hit, of a glance and of a cook-off are lines: no wider on the screen than the recipe says however
//     near, longer than they are wide, more of them, and all out as soon as before;
//   - the first smoke of a hit vehicle (a cook-off's puffs, a wisp from its hatch) is pieces of the filmed column, in one film,
//     never past its last picture; a ship's steam is not; and without the filmed fires it is the soft puffs it was;
//   - wood thrown out of a wood or a hedge is splinters, many times as long as wide, and lies where it lands;
//   - thrown earth is dark lumps, no longer than most_long times their width;
//   - every number is a number, and a barrage lays no more than it may.
//
//     land_scraps_test <battle-fx.json> <battle-fx-land-scraps.json>
//     (built with LAND_SCRAPS_BEFORE: the sum only, against a kit older than the row)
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

	constexpr double Step = 1.0 / 30.0, PerRadian = 1100.0;
	const Vec Up(0.0, 0.0, 1.0);

	double Ground(void*, double X, double Y)
	{
		return 0.03 * X - 0.02 * Y;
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

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, bool bFilm = true)
	{
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetLandGrade(true);
		Kit.SetSoftContact(0.1);
		Kit.SetWind(Vec(2.6, 1.2, 0.0));
		Kit.SetFilmFires(bFilm, false);
		Kit.SetFilmBursts(bFilm);
	}

	uint64_t Folded(uint64_t Sum, const void* From, size_t Bytes)
	{
		const unsigned char* At = static_cast<const unsigned char*>(From);
		for (size_t I = 0; I < Bytes; ++I)
		{
			Sum = (Sum ^ At[I]) * 1099511628211ull;
		}
		return Sum;
	}

	/** Everything the row touches, one thing every third of a second: shells on every ground and on armour, glances, cook-offs
	 *  with and without a jet, a hatch's smoke, a wreck's smoulder and a ship's steam. */
	void Fight(Battle& Kit, int Frame)
	{
		static const char* const Sizes[] = { "grenade", "mortar", "gun75", "how105", "how150", "bomb250" };
		static const char* const Grounds[] = { "earth", "woods", "mud", "snow", "sand", "rock", "town" };
		static const char* const Kinds[] = { "smoke", "smoulder", "vent" };
		if (Frame % 10 != 0 || Frame >= 1200)
		{
			return;
		}
		const int I = Frame / 10;
		const double Now = Frame * Step;
		const Vec At = On(31.0 * (I % 9) - 120.0, 19.0 * (I % 7));
		switch (I % 6)
		{
		case 0: case 3: Kit.Shell(Now, At, Sizes[I / 3 % 6], Grounds[I / 3 % 7]); break;
		case 1: Kit.Shell(Now, At + Up * 1.8, "gun75", "earth", true, Vec(0.4, 0.9, 0.0)); break;
		case 2: Kit.Glance(Now, At + Up * 1.8, Vec(1.0, 0.3, -0.05).Unit(), Vec(-0.7, 0.6, 0.4).Unit(), 75.0, "earth"); break;
		case 4: Kit.CookOff(Now, At + Up * 2.4, Up, 0.8, 5, 3.0, I % 12 == 4 ? 2.0 : 0.0); break;
		default: Kit.Steam(Now, I, At + Up * 2.4, Up, 0.8, 6.0, Kinds[I / 6 % 3]); break;
		}
	}

	Battle::View Watching(int Frame)
	{
		return Frame % 3 == 0 ? Looking(Vec(-60.0, -70.0, 4.0), Vec(0.0, 40.0, 4.0))
			: Frame % 3 == 1 ? Looking(Vec(-260.0, 40.0, 60.0), Vec(0.0, 60.0, 0.0)) : Looking(Vec(20.0, 45.0, 3.0), Vec(0.0, 60.0, 4.0));
	}

	void PrintPlainSum(const FxLamps::JsonRecipe& Recipe)
	{
		uint64_t Sum = 14695981039346656037ull;
		long Laid = 0;
		for (const bool bFilm : { true, false })
		{
			Battle Kit;
			Begin(Kit, Recipe, bFilm);
			for (int Frame = 0; Frame < 1500; ++Frame)
			{
				Fight(Kit, Frame);
				const int Puffs = Kit.Draw(Frame * Step, Watching(Frame));
				Laid += Puffs;
				const size_t Points = static_cast<size_t>(Puffs) * static_cast<size_t>(Kit.PerPuff());
				for (size_t I = 0; I < Points; ++I)
				{
					const double Three[3] = { Kit.Points()[I].X, Kit.Points()[I].Y, Kit.Points()[I].Z };
					Sum = Folded(Sum, Three, sizeof(Three));
				}
				Sum = Folded(Sum, Kit.Colours().data(), Points * 4);
				Sum = Folded(Sum, Kit.Films().data(), std::min(Kit.Films().size(), static_cast<size_t>(Puffs) * Battle::FilmTold) * sizeof(float));
			}
		}
		std::printf("without the overlay: %ld pieces laid in 3000 frames, sum %016llx\n", Laid, static_cast<unsigned long long>(Sum));
	}
}

#ifndef LAND_SCRAPS_BEFORE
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
		char Text[160];
		std::snprintf(Text, sizeof(Text), How, A, B);
		return Text;
	}

	/** One piece of a frame, as the eye sees it: across and along, in pixels, and its middle's colour. */
	struct Seen
	{
		double Wide = 0.0, Long = 0.0;
		Vec Mid;
		int R = 0, G = 0, B = 0, A = 0;
		float Film = 0.0f, Picture = 0.0f;
		bool bNumbers = true;
	};

	std::vector<Seen> Frame(Battle& Kit, double Now, const Battle::View& Eye)
	{
		std::vector<Seen> All;
		const int Puffs = Kit.Draw(Now, Eye);
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(std::max(Puffs, 0)); ++I)
		{
			const Vec* P = &Kit.Points()[I * Each];
			const uint8_t* C = &Kit.Colours()[I * Each * 4];
			Seen S;
			S.Mid = P[0];
			// (the longest way across it as the eye sees it, and its breadth square to that)
			std::vector<std::pair<double, double>> Flat;
			for (size_t K = 0; K < Each; ++K)
			{
				const Vec To = P[K] - Eye.Eye;
				const double Deep = std::max(0.2, To.Dot(Eye.Forward));
				Flat.push_back({ To.Dot(Eye.Right) / Deep * PerRadian, To.Dot(Eye.Up) / Deep * PerRadian });
				S.bNumbers = S.bNumbers && std::isfinite(P[K].X) && std::isfinite(P[K].Y) && std::isfinite(P[K].Z);
				if (C[K * 4 + 3] > S.A)
				{
					S.R = C[K * 4];
					S.G = C[K * 4 + 1];
					S.B = C[K * 4 + 2];
					S.A = C[K * 4 + 3];
				}
			}
			double Ax = 1.0, Ay = 0.0;
			for (const auto& Q : Flat)
			{
				const double X = Q.first - Flat[0].first, Y = Q.second - Flat[0].second, L = std::hypot(X, Y);
				if (2.0 * L > S.Long)
				{
					S.Long = 2.0 * L;
					Ax = X / std::max(L, 1e-9);
					Ay = Y / std::max(L, 1e-9);
				}
			}
			double Low = 0.0, High = 0.0;
			for (const auto& Q : Flat)
			{
				const double Off = (Q.first - Flat[0].first) * -Ay + (Q.second - Flat[0].second) * Ax;
				Low = std::min(Low, Off);
				High = std::max(High, Off);
			}
			S.Wide = High - Low;
			if (!Kit.Films().empty())
			{
				S.Film = Kit.Films()[I * Battle::FilmTold];
				S.Picture = Kit.Films()[I * Battle::FilmTold + 1];
			}
			All.push_back(S);
		}
		return All;
	}

	/** Orange to white and burning: a spark, an ember (a flash's own pieces are far wider than any of them). */
	bool Hot(const Seen& S)
	{
		return S.A > 40 && S.Film == 0.0f && S.R > 90 && S.R > S.G && S.G > S.B && S.Long < 260.0;
	}

	void CheckSparks(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		double Most = 0.0;
		Laid.Find("scraps.hot.most_px", Most);
		// (what hits, and how long after it only sparks are left to see beside its smoke)
		for (int Kind = 0; Kind < 3; ++Kind)
		{
			const char* const Name = Kind == 0 ? "a glance" : Kind == 1 ? "a shell on armour" : "a cook-off";
			double Last[2] = { 0.0, 0.0 };
			std::vector<double> Wide[2]; // (of every one in every frame; and beside them the glancing shot's own glow, a later pop's flash)
			for (int With = 0; With < 2; ++With)
			{
				for (int Try = 0; Try < 12; ++Try)
				{
					Battle Kit;
					Begin(Kit, With ? Laid : Plain);
					const Vec At = On(7.0 * Try, 0.0, 1.8);
					if (Kind == 0) Kit.Glance(0.0, At, Vec(1.0, 0.2, -0.05).Unit(), Vec(-0.6, 0.7, 0.4).Unit(), 75.0, "earth");
					else if (Kind == 1) Kit.Shell(0.0, At, "gun75", "earth", true, Vec(0.0, 1.0, 0.0));
					else Kit.CookOff(0.0, At, Up, 0.8, 4, 1.5, 0.0);
					for (int F = 0; F < 240; ++F)
					{
						const double T = F * Step;
						for (const Seen& S : Frame(Kit, T, Looking(At + Vec(-3.0, -11.0, 0.4), At + Up * 1.0)))
						{
							// (past the flash; dust and smoke are wide and never this bright)
							if (T < 0.12 || !Hot(S) || S.Wide > 40.0) continue;
							Wide[With].push_back(S.Wide);
							Last[With] = std::max(Last[With], T);
						}
					}
				}
			}
			double Mid[2] = { 0.0, 0.0 }, Thin = 0.0;
			for (int With = 0; With < 2; ++With)
			{
				std::sort(Wide[With].begin(), Wide[With].end());
				Mid[With] = Wide[With].empty() ? 0.0 : Wide[With][Wide[With].size() / 2];
			}
			for (const double W : Wide[1]) Thin += W <= Most + 1.1 ? 1.0 / static_cast<double>(Wide[1].size()) : 0.0;
			std::printf("  %s, from 11 m: %zu sparks in its frames, half of them wider than %.1f px, the last at %.2f s; with the overlay %zu, %.1f px, %.2f s\n",
				Name, Wide[0].size(), Mid[0], Last[0], Wide[1].size(), Mid[1], Last[1]);
			Check(std::string(Name) + "'s sparks are thin lines however near", Wide[1].size() > 20 && Thin > 0.9, Said("%.0f in 100 no wider than %.1f px and an edge", 100.0 * Thin, Most));
			Check(std::string(Name) + "'s sparks were wider", Mid[0] > 1.25 * Mid[1]);
			Check(std::string(Name) + " throws more of them", Wide[1].size() > Wide[0].size() * 13 / 10);
			Check(std::string(Name) + "'s are out no later", Last[1] <= Last[0] + 0.25, Said("%.2f s, before %.2f s", Last[1], Last[0]));
		}
	}

	void CheckSmoke(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		for (int Kind = 0; Kind < 4; ++Kind)
		{
			const char* const Name = Kind == 0 ? "a cook-off's smoke" : Kind == 1 ? "a hatch's smoke" : Kind == 2 ? "a wreck's smoulder" : "a ship's steam";
			int Filmed[3] = { 0, 0, 0 }, Soft = 0, Pieces[3] = { 0, 0, 0 };
			bool bGood = true;
			for (int Way = 0; Way < 3; ++Way) // (without the overlay; with it; with it, but no filmed fires)
			{
				Battle Kit;
				Begin(Kit, Way == 0 ? Plain : Laid, Way < 2);
				const Vec At = On(0.0, 0.0, 2.4);
				if (Kind == 0) Kit.CookOff(0.0, At, Up, 0.8, 5, 2.0, 0.0);
				else Kit.Steam(0.0, 5, At, Up, 0.8, 6.0, Kind == 1 ? "smoke" : Kind == 2 ? "smoulder" : "vent");
				for (int F = 0; F < 300; ++F)
				{
					for (const Seen& S : Frame(Kit, F * Step, Looking(At + Vec(-14.0, -26.0, 1.0), At + Up * 5.0)))
					{
						++Pieces[Way];
						bGood = bGood && S.bNumbers && S.Picture >= 0.0f && S.Picture < 2.0f * Battle::FilmFrames;
						if (S.Film == 2.0f) ++Filmed[Way];
						else if (Way == 1 && S.Wide > 60.0 && S.R < 200) ++Soft;
					}
				}
			}
			std::printf("  %s: %d pieces in its frames, %d of them filmed; with the overlay %d and %d (%d wide soft ones left); without the filmed fires %d and %d\n",
				Name, Pieces[0], Filmed[0], Pieces[1], Filmed[1], Soft, Pieces[2], Filmed[2]);
			Check(std::string(Name) + ": every number in its range", bGood);
			Check(std::string(Name) + ": not of the film before", Filmed[0] == 0 && Filmed[2] == 0);
			if (Kind < 3) Check(std::string(Name) + " is of the film", Filmed[1] > 100);
			else Check(std::string(Name) + " stays steam", Filmed[1] == 0 && Pieces[1] == Pieces[0]);
		}
	}

	void CheckEarthAndWood(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		double Longest = 0.0;
		Laid.Find("burst.debris.clods.most_long", Longest);
		for (const char* const Where : { "earth", "woods" })
		{
			const bool bWoods = std::string(Where) == "woods";
			int Slivers[2] = { 0, 0 }, Pieces[2] = { 0, 0 };
			double Bright[2] = { 0.0, 0.0 };
			for (int With = 0; With < 2; ++With)
			{
				for (int Try = 0; Try < 6; ++Try)
				{
					Battle Kit;
					Begin(Kit, With ? Laid : Plain);
					const Vec At = On(9.0 * Try, 0.0);
					Kit.Shell(0.0, At, "how105", Where);
					for (int F = 12; F < 75; F += 3)
					{
						for (const Seen& S : Frame(Kit, F * Step, Looking(At + Vec(-8.0, -30.0, 2.0), At + Up * 5.0)))
						{
							// (a solid thing: no film, not see-through, small)
							if (S.Film != 0.0f || S.A < 225 || S.Long > 40.0 || S.Long < 5.0) continue;
							++Pieces[With];
							Bright[With] += (S.R + S.G + S.B) / 3.0;
							if (S.Long > 5.0 * S.Wide) ++Slivers[With];
						}
					}
				}
				Bright[With] /= std::max(Pieces[With], 1);
			}
			std::printf("  a 105 on %s: %d solid pieces in its frames, mean light %.0f, %d of them slivers; with the overlay %d, %.0f, %d\n",
				Where, Pieces[0], Bright[0], Slivers[0], Pieces[1], Bright[1], Slivers[1]);
			Check(std::string("clods still fly on ") + Where, Pieces[1] > Pieces[0] / 3 && Pieces[1] > 100);
			Check(std::string("they are darker on ") + Where, Bright[1] < 0.85 * Bright[0], Said("%.0f, before %.0f", Bright[1], Bright[0]));
			if (bWoods) Check("splinters fly out of a wood", Slivers[1] > 30 && Slivers[1] > 3 * Slivers[0]);
			else Check("none out of a field", Slivers[1] == 0, Said("%.0f, lumps are %.1f times as long as wide at most", Slivers[1], Longest));
		}
	}

	/** A lens a few metres from a shell: earth that flies by it (scraps.lens). */
	void CheckLens(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		int Close[2] = { 0, 0 }, Off[2] = { 0, 0 };
		double Longest[2] = { 0.0, 0.0 };
		for (int With = 0; With < 2; ++With)
		{
			for (int Try = 0; Try < 40; ++Try)
			{
				Battle Kit;
				Begin(Kit, With ? Laid : Plain);
				const Vec At = On(9.0 * Try, 0.0), Lens = At + Vec(-9.0 + 0.1 * Try, -8.0, 1.8);
				Kit.Shell(0.0, At, "how105", Try % 2 ? "earth" : "woods");
				for (int F = 6; F < 90; ++F)
				{
					const Battle::View Eye = Looking(Lens, At + Up * 2.0);
					for (const Seen& S : Frame(Kit, F * Step, Eye))
					{
						if (S.Film != 0.0f || S.A < 225 || S.R + S.G + S.B > 330) continue;
						const double Deep = (S.Mid - Lens).Dot(Eye.Forward);
						if (Deep > 0.2 && Deep < 4.0) ++Close[With];
						if (Deep > 0.2 && Deep < 8.0) Longest[With] = std::max(Longest[With], S.Long);
						if (Deep > 8.5) ++Off[With];
					}
				}
			}
		}
		std::printf("  earth by the lens: %d solid pieces nearer than 4 m, the longest %.0f px, %d past 8.5 m; with the overlay %d, %.0f, %d\n",
			Close[0], Longest[0], Off[0], Close[1], Longest[1], Off[1]);
		Check("without it clods cross close to the lens", Close[0] > 10);
		Check("with it none stands solid nearer than 4 m", Close[1] == 0, Said("%.0f", Close[1]));
		Check("nor is one large in the picture", Longest[1] < 0.6 * Longest[0], Said("%.0f px, before %.0f", Longest[1], Longest[0]));
		Check("and they still fly farther off", Off[1] > 1000 && Off[1] > Off[0] / 3);
	}

	void CheckRoom(const FxLamps::JsonRecipe& Plain, const FxLamps::JsonRecipe& Laid)
	{
		double Total[2] = { 0.0, 0.0 };
		int Most[2] = { 0, 0 };
		bool bGood = true;
		for (int With = 0; With < 2; ++With)
		{
			Battle Kit;
			Begin(Kit, With ? Laid : Plain);
			for (int F = 0; F < 1500; ++F)
			{
				Fight(Kit, F);
				if (F % 2) { Kit.Draw(F * Step, Watching(F)); continue; }
				for (const Seen& S : Frame(Kit, F * Step, Watching(F))) bGood = bGood && S.bNumbers;
				Total[With] += Kit.PuffsDrawn();
				Most[With] = std::max(Most[With], Kit.PuffsDrawn());
			}
		}
		Check("in a whole fight every number is a number", bGood);
		Check("a whole fight lays about as many pieces as before", Total[1] < 1.12 * Total[0],
			Said("%.0f in its frames, before %.0f", Total[1], Total[0]) + Said("; at most %.0f and %.0f at once", Most[1], Most[0]));
	}
}
#endif

int main(int Count, char** Args)
{
	FxLamps::JsonRecipe Plain;
	if (Count < 2 || !ReadRecipe(Args[1], Plain))
	{
		std::printf("land_scraps_test <battle-fx.json> <battle-fx-land-scraps.json>\n");
		return 2;
	}
	PrintPlainSum(Plain);
#ifndef LAND_SCRAPS_BEFORE
	FxLamps::JsonRecipe Laid = Plain;
	if (Count < 3 || !ReadRecipe(Args[2], Laid))
	{
		return 2;
	}
	CheckSparks(Plain, Laid);
	CheckSmoke(Plain, Laid);
	CheckEarthAndWood(Plain, Laid);
	CheckLens(Plain, Laid);
	CheckRoom(Plain, Laid);
	std::printf("land scraps: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
#else
	return 0;
#endif
}
