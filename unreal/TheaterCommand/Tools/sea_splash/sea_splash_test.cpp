// The columns of water that a sea battle's shells, bombs and torpedoes throw up, as moving pictures (Effects/TheaterFxCore's
// SetFilmWater; the owner's MacBook Air, 24 December 2026: built of a few strips they stood like white claws), with the
// game's own recipes and the kit's own code, no engine. (That a kit not asked for them lays every frame as before, to the
// byte, is Tools/sea_fire's sum, which has shells in the sea.)
//
//   - every naval row's column is one filmed piece from the hit to its end, in one film, never backward and never past its
//     last picture, and every number told of it is in its range and every point a number;
//   - it stands on the sea where it struck, as high as its row says, about as long as its row's own times;
//   - no column comes or goes at a stroke, nor stands across the lens;
//   - a torpedo's goes over her deck and has a dark foot while it goes up; a shell's has neither;
//   - a salvo's columns are not all alike;
//   - a row that does not stand (the land battle's shells in a river) is laid as it was;
//   - it asks for fewer places of the kit's room than the strips did;
//   - and through every recorded battle, all its shells and near misses watched from beside the fall of shot: no more pieces
//     and no more of the processor's time than the strips, a column for every one of them, and never a number out of its range.
//
//     Tools/sea_splash/run.sh [out folder]
//     sea_splash_test <battle-fx.json> <battle-fx-sea-splashes.json> <battle-fx-sea-torpedo.json> [recordings...]
#include "../fx_lamps/fx_lamps_recipe.h"
#include "Battle/SeaDeluge.h"
#include "Battle/SeaFeed.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaSplashRows.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <map>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	constexpr int Told = Battle::FilmTold;
	constexpr double Step = 1.0 / 30.0;
	int Checks = 0, Failed = 0;

	void Check(const std::string& What, bool bPassed, const std::string& Why = "")
	{
		++Checks;
		Failed += bPassed ? 0 : 1;
		std::printf("  %s %s%s%s\n", bPassed ? "ok  " : "FAIL", What.c_str(), Why.empty() ? "" : ": ", Why.c_str());
	}

	double Sea(void*, double, double)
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

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, bool bFilm)
	{
		Kit.Setup(&Recipe, &Sea, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.UseSea();
		Kit.SetWind(Vec(6.0, 2.0, 0.0));
		Kit.SetFilm(true, true);
		Kit.SetFilmWater(bFilm);
	}

	/** One laid column of a frame. */
	struct Column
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
		double FootLight() const { const uint8_t* C = Colours + 4 * (1 + Ring + Ring / 8); return (C[0] + C[1] + C[2]) / 765.0; }
		double HeadLight() const { const uint8_t* C = Colours + 4 * (1 + Ring + 5 * Ring / 8); return (C[0] + C[1] + C[2]) / 765.0; }
	};

	std::vector<Column> Columns(const Battle& Kit, int Puffs, float Film = 5.0f)
	{
		std::vector<Column> All;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(Puffs) && !Kit.Films().empty(); ++I)
		{
			if (Kit.Films()[I * Told] == Film)
			{
				All.push_back({ &Kit.Points()[I * Each], &Kit.Colours()[I * Each * 4], &Kit.Films()[I * Told], Kit.Ring() });
			}
		}
		return All;
	}

	std::string Said(const char* How, double A, double B)
	{
		char Text[96];
		std::snprintf(Text, sizeof(Text), How, A, B);
		return Text;
	}

	struct Row
	{
		const char* Name;
		double LeastM, MostM, LeastS, MostS; // (spout_m; and rise_s, hang_s and curtain_s together, with the quarter that FilmColumn may take or give)
		bool bTorpedo;
	};

	void CheckRow(const FxLamps::JsonRecipe& Recipe, const Row& Of)
	{
		const std::string Name = std::string(Of.Name) + ": ";
		int WasMost = 0, IsMost = 0;
		bool bOne = true, bRange = true, bNumbers = true, bForward = true, bSeated = true, bPlain = true, bSkirt = true;
		int MostLow = 0;
		double SkirtLast = 0.0;
		double Eaten = 0.0, Lasts = 0.0;
		double Highest = 0.0, Lowest = 1e9, Longest = 0.0, Shortest = 1e9, Jump = 0.0, Over = 1e9, DarkFoot = 1.0, LateFoot = 1.0, PaleFoot = 1e9;
		for (int Shot = 0; Shot < 6; ++Shot)
		{
			Battle Was, Is;
			Begin(Was, Recipe, false);
			Begin(Is, Recipe, true);
			const Vec At(20.0 * Shot, 0.0, 0.0), Inboard = Of.bTorpedo ? Vec(1.0, 0.0, 0.0) : Vec();
			const Battle::View Eye = Looking(At + Vec(-30.0 * Shot, -420.0, 12.0 + 60.0 * Shot), At + Vec(0.0, 0.0, 20.0));
			for (int Warm = 0; Warm < Shot; ++Warm)
			{
				Was.Shell(0.0, At + Vec(0.0, 900.0, 0.0), Of.Name, "water"); // (other dice for each)
				Is.Shell(0.0, At + Vec(0.0, 900.0, 0.0), Of.Name, "water");
			}
			Was.Draw(0.0, Eye);
			Is.Draw(0.0, Eye);
			const double Hit = 20.0;
			double Film = -1.0, First = -1.0, Last = -1.0, WasAlpha = 0.0, LastSeen = 0.0;
			for (int Frame = 0; Frame < 1050; ++Frame)
			{
				const double Now = Hit + Frame * Step;
				if (Frame == 0)
				{
					Was.Shell(Now, At, Of.Name, "water", false, Inboard);
					Is.Shell(Now, At, Of.Name, "water", false, Inboard);
				}
				WasMost = std::max(WasMost, Was.Draw(Now, Eye));
				const int Puffs = Is.Draw(Now, Eye);
				IsMost = std::max(IsMost, Puffs);
				std::vector<Column> All = Columns(Is, Puffs);
				All.erase(std::remove_if(All.begin(), All.end(), [&](const Column& C) { return (C.Foot() - At).Length() > 300.0; }), All.end());
				// (the column itself is by far the highest: the others are the low splashes round its foot, which hide its lower edge)
				std::sort(All.begin(), All.end(), [](const Column& A, const Column& B) { return (A.Head() - A.Foot()).Length() > (B.Head() - B.Foot()).Length(); });
				const size_t Low = All.empty() ? 0 : All.size() - 1;
				MostLow = std::max(MostLow, static_cast<int>(Low));
				for (size_t L = 1; L < All.size(); ++L)
				{
					const Vec Base = All[L].Foot() - All[0].Foot();
					bSkirt = bSkirt && (All[L].Head() - All[L].Foot()).Length() < 0.36 * (All[0].Head() - All[0].Foot()).Length() && std::hypot(Base.X, Base.Y) < 0.42 * Of.MostM;
					SkirtLast = std::max(SkirtLast, Now - Hit);
				}
				All.resize(std::min<size_t>(All.size(), 1));
				const double Alpha = All.empty() ? 0.0 : All[0].Alpha() * (1.0 - static_cast<double>(All[0].Film[4]));
				Jump = std::max(Jump, Frame > 1 ? std::fabs(Alpha - WasAlpha) : 0.0);
				WasAlpha = Alpha;
				bPlain = bPlain && (All.empty() || static_cast<size_t>(Puffs) > All.size() + Low);
				if (All.empty())
				{
					continue;
				}
				const Column& C = All[0];
				First = First < 0.0 ? Now : First;
				bOne = bOne && (Last < 0.0 || Now - Last < 1.5 * Step);
				Last = Now;
				const double Picture = static_cast<double>(C.Film[1]), Half = Picture < Battle::WaterFrames ? 0.0 : Battle::WaterFrames;
				bForward = bForward && Picture >= Film && Picture <= Half + Battle::WaterFrames - 1.0 && (Film < 0.0 || (Film < Battle::WaterFrames) == (Half < 1.0));
				Film = Picture;
				Eaten = std::max(Eaten, static_cast<double>(C.Film[4]));
				LastSeen = C.Alpha();
				bRange = bRange && std::fabs(C.Film[2]) + C.Film[3] <= 1.0f && C.Film[3] >= 0.0f && C.Film[4] >= 0.0f && C.Film[4] <= 1.0f && C.Film[5] >= 0.0f && C.Film[5] <= 1.0f;
				for (int I = 0; I < Is.PerPuff(); ++I)
				{
					bNumbers = bNumbers && std::isfinite(C.Points[I].X) && std::isfinite(C.Points[I].Y) && std::isfinite(C.Points[I].Z);
				}
				const Vec Foot = C.Foot();
				bSeated = bSeated && std::hypot(Foot.X - At.X, Foot.Y - At.Y) < 3.0 && Foot.Z < 0.0 && Foot.Z > -0.05 * Of.MostM;
				const double Age = Now - Hit;
				if (Shot == 0 && Age > 0.3 && Age < 0.4)
				{
					DarkFoot = C.FootLight() / C.HeadLight();
				}
				if (Shot == 0 && Age > 7.0 && Age < 7.2)
				{
					LateFoot = C.FootLight() / C.HeadLight();
				}
				PaleFoot = std::min(PaleFoot, C.FootLight() / std::max(C.HeadLight(), 1e-3));
				if (Shot == 0)
				{
					// (from the sea's own height the picture stands upright: its column's height out of the picture's)
					const double High = (C.Head().Z - Foot.Z) * Battle::WaterHighM / Battle::WaterTallM;
					Highest = std::max(Highest, High);
					Lowest = std::min(Lowest, High);
				}
				if (Age > 2.0 && Age < 2.1)
				{
					Over = std::min(Over, C.Head().X - Foot.X);
				}
			}
			Longest = std::max(Longest, Last - First);
			Lasts = std::max(Lasts, LastSeen);
			Shortest = std::min(Shortest, Last - First);
		}
		Check(Name + "one filmed piece from the hit to its end, over its foam", bOne && bPlain && Shortest > 0.0);
		Check(Name + "low splashes round its foot, gone before it is", bSkirt && MostLow >= 3 && MostLow <= 7 && SkirtLast > 0.4 * Shortest && SkirtLast < 0.99 * Shortest, Said("%.0f of them at once, the last gone at %.1f s", MostLow, SkirtLast));
		Check(Name + "once through one film, never backward", bForward);
		Check(Name + "every number told of it is in its range, every point a number", bRange && bNumbers);
		Check(Name + "it stands on the sea where it struck", bSeated);
		Check(Name + "as high as its row", Highest <= 1.09 * Of.MostM && Lowest >= 0.91 * Of.LeastM, Said("%.0f to %.0f m", Lowest, Highest));
		Check(Name + "about as long as its row's times", Shortest >= Of.LeastS && Longest <= Of.MostS, Said("%.1f to %.1f s", Shortest, Longest));
		Check(Name + "never comes or goes at a stroke", Jump < 0.12, Said("%.3f of it a frame at most%.0s", Jump, 0.0));
		// (eaten away whole, the thickest bits of its last mist stood on for a moment as hard white scraps)
		Check(Name + "its last mist thins out, and is not eaten into scraps", Lasts < 0.04 && Eaten <= 0.3, Said("%.3f of it in its last frame, %.2f eaten", Lasts, Eaten));
		Check(Name + (Of.bTorpedo ? "leans over her deck" : "stands where it is"), Of.bTorpedo ? Over > 1.5 : true, Said("%.1f m at 2 s%.0s", Over, 0.0));
		Check(Name + (Of.bTorpedo ? "a dark foot as it goes up, white later" : "white from its foot"), Of.bTorpedo ? DarkFoot < 0.6 && LateFoot > 0.97 : PaleFoot > 0.97, Said("%.2f of its head's light, %.2f at 7 s", Of.bTorpedo ? DarkFoot : PaleFoot, LateFoot));
		Check(Name + "fewer pieces than its strips were", IsMost * 3 < WasMost * 2, Said("%.0f, not %.0f", IsMost, WasMost));
	}

	void CheckSalvo(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Kit;
		Begin(Kit, Recipe, true);
		const Battle::View Eye = Looking(Vec(0.0, -900.0, 30.0), Vec(0.0, 0.0, 20.0));
		for (int Shot = 0; Shot < 12; ++Shot)
		{
			Kit.Shell(0.0, Vec(40.0 * (Shot - 6), 0.0, 0.0), "sea_heavy", "water");
		}
		Kit.Draw(0.0, Eye);
		std::vector<Column> All = Columns(Kit, Kit.Draw(2.0, Eye));
		// (without the low splashes round their feet)
		All.erase(std::remove_if(All.begin(), All.end(), [](const Column& C) { return C.Head().Z - C.Foot().Z < 40.0; }), All.end());
		int Alike = 0, Films = 0, Turned = 0;
		for (size_t I = 0; I < All.size(); ++I)
		{
			Films += All[I].Film[1] >= static_cast<float>(Battle::WaterFrames) ? 1 : 0;
			Turned += All[I].Corner(1).X < All[I].Corner(0).X ? 1 : 0;
			for (size_t J = 0; J < I; ++J)
			{
				const bool bSameFilm = (All[I].Film[1] >= 64.0f) == (All[J].Film[1] >= 64.0f), bSameWay = (All[I].Corner(1).X < All[I].Corner(0).X) == (All[J].Corner(1).X < All[J].Corner(0).X);
				const double Taller = (All[I].Head().Z - All[I].Foot().Z) / (All[J].Head().Z - All[J].Foot().Z), Wider = All[I].Wide() / All[J].Wide();
				Alike += bSameFilm && bSameWay && std::fabs(Taller - 1.0) < 0.02 && std::fabs(Wider - 1.0) < 0.02 ? 1 : 0;
			}
		}
		Check("a salvo of twelve has its twelve columns", All.size() == 12, std::to_string(All.size()));
		Check("out of both films, some of them turned round", Films > 1 && Films < 11 && Turned > 1 && Turned < 11, std::to_string(Films) + " of the second, " + std::to_string(Turned) + " turned");
		Check("no two of them alike", Alike == 0, std::to_string(Alike) + " pairs");
	}

	/** What a miss flings out on every side (SetFilmFling): the pieces of its own film beside the column of each row. */
	void CheckFling(const FxLamps::JsonRecipe& Recipe, const Row& Of)
	{
		const std::string Name = std::string(Of.Name) + " flung: ";
		int MostOff = 0, MostOn = 0, Bursts = 9, MostBursts = 0;
		bool bForward = true, bRange = true, bSame = true, bOnce = true;
		double Widest = 0.0, Narrowest = 1e9, WasWide = 0.0, Tallest = 0.0, Jump = 0.0, Soonest = 1e9;
		for (int Shot = 0; Shot < 6; ++Shot)
		{
			Battle Plain, Off, On;
			Begin(Plain, Recipe, true);
			Begin(Off, Recipe, true);
			Begin(On, Recipe, true);
			Off.SetFilmFling(false);
			On.SetFilmFling(true);
			const Vec At(25.0 * Shot, 0.0, 0.0);
			const Battle::View Eye = Looking(At + Vec(-20.0 * Shot, -420.0, 12.0 + 40.0 * Shot), At + Vec(0.0, 0.0, 20.0));
			for (Battle* Kit : { &Plain, &Off, &On })
			{
				for (int Warm = 0; Warm < Shot; ++Warm)
				{
					Kit->Shell(0.0, At + Vec(0.0, 900.0, 0.0), Of.Name, "water"); // (other dice for each)
				}
				Kit->Draw(0.0, Eye);
			}
			struct Seen { double Film, Alpha, Wide; };
			std::vector<Seen> Last;
			double Wide = 0.0;
			const double Hit = 20.0;
			for (int Frame = 0; Frame < 1050; ++Frame)
			{
				const double Now = Hit + Frame * Step;
				if (Frame == 0)
				{
					for (Battle* Kit : { &Plain, &Off, &On })
					{
						Kit->Shell(Now, At, Of.Name, "water");
					}
				}
				const int A = Plain.Draw(Now, Eye), B = Off.Draw(Now, Eye), C = On.Draw(Now, Eye);
				bSame = bSame && A == B;
				for (size_t I = 0; bSame && I < static_cast<size_t>(A * Plain.PerPuff()); ++I)
				{
					bSame = Plain.Points()[I].X == Off.Points()[I].X && Plain.Points()[I].Y == Off.Points()[I].Y && Plain.Points()[I].Z == Off.Points()[I].Z;
				}
				MostOff = std::max(MostOff, B);
				MostOn = std::max(MostOn, C);
				bSame = bSame && Columns(Off, B, 9.0f).empty();
				std::vector<Seen> Here;
				for (const Column& F : Columns(On, C, 9.0f))
				{
					bRange = bRange && F.Film[1] >= 0.0f && F.Film[1] < 2.0f * Battle::FlingFrames && std::isfinite(F.Foot().Length()) && std::isfinite(F.Head().Length()) && std::fabs(F.Foot().Z) < 0.1 * Of.MostM;
					Here.push_back({ F.Film[1], F.Alpha() * (1.0 - static_cast<double>(F.Film[4])), F.Wide() });
					Wide = std::max(Wide, F.Wide());
					Tallest = std::max(Tallest, F.Head().Z - F.Foot().Z);
					Soonest = std::min(Soonest, Now - Hit);
				}
				// (told apart by their widths, which do not change: none goes back in its film, comes twice or goes at a stroke)
				for (const Seen& Is : Here)
				{
					const auto Was = std::find_if(Last.begin(), Last.end(), [&](const Seen& One) { return std::fabs(One.Wide - Is.Wide) < 1.0e-3 * Is.Wide; });
					bForward = bForward && (Was == Last.end() || Is.Film >= Was->Film);
					Jump = std::max(Jump, Was == Last.end() ? 0.0 : std::fabs(Is.Alpha - Was->Alpha));
				}
				for (const Seen& Was : Last)
				{
					const bool bGone = std::none_of(Here.begin(), Here.end(), [&](const Seen& One) { return std::fabs(One.Wide - Was.Wide) < 1.0e-3 * Was.Wide; });
					Jump = std::max(Jump, bGone ? Was.Alpha : 0.0);
				}
				if (Frame == 60)
				{
					Bursts = std::min(Bursts, static_cast<int>(Here.size()));
				}
				MostBursts = std::max(MostBursts, static_cast<int>(Here.size()));
				bOnce = bOnce && (Frame < 1049 || Here.empty());
				Last = Here;
			}
			Widest = std::max(Widest, Wide);
			Narrowest = std::min(Narrowest, Wide);
			WasWide = std::max(WasWide, Wide);
		}
		const int Two = Of.LeastM >= 28.0 ? 2 : 1;
		Check(Name + "off, every column is laid as it was", bSame);
		Check(Name + (Two == 2 ? "two bursts, one before it and one behind" : "one burst before it"), Bursts == Two && MostBursts == Two, std::to_string(Bursts) + " to " + std::to_string(MostBursts));
		Check(Name + "from the moment it strikes, and gone by the end", Soonest < 0.05 && bOnce, Said("%.3f s%.0s", Soonest, 0.0));
		Check(Name + "once through its film, never backward, every number in its range", bForward && bRange);
		Check(Name + "flung wider than it is high", Narrowest > 1.4 * Of.LeastM && Widest < 2.6 * Of.MostM, Said("%.0f to %.0f m", Narrowest, Widest));
		Check(Name + "never higher than the column's own film", Tallest < 1.35 * Of.MostM, Said("%.0f m%.0s", Tallest, 0.0));
		Check(Name + "never comes or goes at a stroke", Jump < 0.12, Said("%.3f of it a frame at most%.0s", Jump, 0.0));
		Check(Name + "one piece more than before at the most", MostOn <= MostOff + 1, std::to_string(MostOn) + ", not " + std::to_string(MostOff));
	}

	/** Where that water comes down on a ship (Battle/SeaDeluge), and what the kit lays there. */
	void CheckAboard(const FxLamps::JsonRecipe& Recipe)
	{
		SeaDeluge::Ship Her;
		Her.X = 5000.0;
		Her.Y = 7000.0;
		Her.Heading = 0.7;
		Her.Speed = 14.0;
		Her.Long = 180.0;
		Her.Beam = 18.0;
		const double High = SeaDeluge::HighOf("sea_medium"), Ax = std::sin(Her.Heading), Ay = std::cos(Her.Heading);
		int Near = 0, Far = 0, Shots = 0, Most = 0;
		bool bOn = true, bTold = true, bSide = true, bGoes = true;
		double Soonest = 1e9, Latest = 0.0, Up = 0.0;
		for (int Shot = 0; Shot < 400; ++Shot)
		{
			const double Along = -60.0 + 120.0 * (Shot % 20) / 19.0, Side = Shot % 2 == 0 ? 1.0 : -1.0;
			auto At = [&](double Off) { return Vec(Her.X + Along * Ax + Side * (9.0 + Off) * Ay, Her.Y + Along * Ay - Side * (9.0 + Off) * Ax, 0.0); };
			const Vec Close = At(4.0), Off = At(22.0), Past = At(SeaDeluge::ReachOf(High) + 0.5);
			const std::vector<SeaDeluge::Fall> Falls = SeaDeluge::Over(Close.X, Close.Y, High, Her, static_cast<uint64_t>(Shot)), Again = SeaDeluge::Over(Close.X, Close.Y, High, Her, static_cast<uint64_t>(Shot));
			++Shots;
			Near += static_cast<int>(Falls.size());
			Far += static_cast<int>(SeaDeluge::Over(Off.X, Off.Y, High, Her, static_cast<uint64_t>(Shot)).size());
			Most = std::max(Most, static_cast<int>(Falls.size()));
			bTold = bTold && Falls.size() == Again.size() && SeaDeluge::Over(Past.X, Past.Y, High, Her, 1).empty();
			double Last = 9.0;
			for (size_t I = 0; I < Falls.size(); ++I)
			{
				const SeaDeluge::Fall& F = Falls[I];
				const double Fore = (F.X - Her.X) * Ax + (F.Y - Her.Y) * Ay, Beam = (F.X - Her.X) * Ay - (F.Y - Her.Y) * Ax;
				bOn = bOn && std::fabs(Fore) <= 90.0 && std::fabs(Beam) <= 9.0;
				bSide = bSide && Beam * Side < Last;
				Last = Beam * Side;
				// (by the time it falls that place on her is where the column flung it: within its reach of the shell)
				bGoes = bGoes && std::hypot(F.X + Her.Speed * F.After * Ax - Close.X, F.Y + Her.Speed * F.After * Ay - Close.Y) < 1.2 * SeaDeluge::ReachOf(High);
				bTold = bTold && F.X == Again[I].X && F.Y == Again[I].Y && F.After == Again[I].After;
				Soonest = std::min(Soonest, F.After);
				Latest = std::max(Latest, F.After);
				Up = std::max(Up, F.High);
			}
		}
		Check("water aboard: a shell close beside her drenches her, one farther off less, one out of reach not", Near > 2 * Shots && Far > 0 && Far < Near && Most <= 6 && bTold, Said("%.1f falls, not %.1f", 1.0 * Near / Shots, 1.0 * Far / Shots));
		Check("water aboard: on her, her near side first, where the column flung it", bOn && bSide && bGoes);
		Check("water aboard: down again when water thrown so high is", Soonest > 1.0 && Latest < 5.0 && Up < 7.0, Said("%.1f to %.1f s", Soonest, Latest));
		Check("water aboard: none from a boat's gun or a row that has no column", SeaDeluge::HighOf("sea_small") <= 0.0 && SeaDeluge::HighOf("how105") <= 0.0 && SeaDeluge::HighOf("sea_heavy") > SeaDeluge::HighOf("sea_light"));

		Battle Off, On;
		Begin(Off, Recipe, true);
		Begin(On, Recipe, true);
		On.SetFilmFling(true);
		On.SetSeaUp([](double, double) { return 4.0; }); // (a sea that has risen under her: her deck has not)
		const Vec Deck(0.0, 0.0, 7.0), Goes(14.0, 0.0, 0.0);
		const bool bOff = Off.WaterAboard(0.0, Deck, Goes, 2.0, 5.0), bLaid = On.WaterAboard(0.0, Deck, Goes, 2.0, 5.0);
		const Battle::View Eye = Looking(Vec(30.0, -150.0, 12.0), Vec(30.0, 0.0, 8.0));
		bool bBefore = true, bSits = true, bWith = true, bSoft = true;
		int Frames = 0;
		for (int Frame = 0; Frame < 600; ++Frame)
		{
			const double Now = Frame * Step;
			const std::vector<Column> All = Columns(On, On.Draw(Now, Eye), 9.0f);
			bBefore = bBefore && (Now >= 2.0 || All.empty());
			for (const Column& C : All)
			{
				++Frames;
				bSits = bSits && std::fabs(C.Foot().Z - Deck.Z) < 0.6;
				bSoft = bSoft && C.Film[5] > 0.99f;
				bWith = bWith && std::fabs(C.Foot().X - 14.0 * Now) < 0.35 * 14.0 * (Now - 2.0) + 0.5;
			}
		}
		Check("water aboard: breaks on her deck when it is down, and goes on with her", !bOff && bLaid && bBefore && bSits && bWith && Frames > 60 && Frames < 360 && On.Draw(12.0, Eye) == 0, std::to_string(Frames) + " frames");
		Check("water aboard: its foot is lost in its own white, never a line ruled over her deck", bSoft && Frames > 0);
	}

	/** The spray round the stream of a hose that plays on a fire (HoseWater), told every frame as the scene tells it: the kit's own
	 * clock is a frame behind. */
	void CheckHose(const FxLamps::JsonRecipe& Recipe)
	{
		Battle On;
		Begin(On, Recipe, true);
		On.SetFilmFling(true);
		// (off her starboard side as she runs along X at 14 metres a second)
		const Vec Goes(0.0, 14.0, 4.0), Down(0.0, 0.0, -9.81);
		constexpr double Lasts = 2.0 * 4.0 / 9.81, High = 9.0, Shut = 4.0;
		const Battle::View Eye = Looking(Vec(30.0, -20.0, 14.0), Vec(30.0, 8.0, 9.0));
		int Most = 0, Stray = 0, Bare = 0, Seen = 0, Early = 0;
		for (int Frame = 0; Frame * Step < 9.0; ++Frame)
		{
			const double Now = Frame * Step;
			if (Now < Shut) On.HoseWater(Now - Step, 7, Now, Vec(14.0 * Now, 0.0, High), Goes, Down, Lasts, 1.0, 20.0);
			const int Puffs = On.Draw(Now, Eye);
			Most = std::max(Most, Puffs);
			Early += Frame == 0 ? Puffs : 0;
			bool Has[8] = {};
			const size_t Each = static_cast<size_t>(On.PerPuff());
			for (size_t I = 0; I < static_cast<size_t>(Puffs); ++I)
			{
				Vec Middle;
				for (size_t K = 0; K < Each; ++K)
				{
					const auto& P = On.Points()[I * Each + K];
					Middle = Middle + Vec(P.X, P.Y, P.Z) * (1.0 / static_cast<double>(Each));
				}
				if (Middle.Y < 0.5 || Middle.Y >= 8.5 || Now > Shut) continue;
				// (as those on her deck see it, on its way: over the place where it is by now)
				const double T = Middle.Y / Goes.Y, Off = std::hypot(Middle.X - 14.0 * Now, Middle.Z - (High + Goes.Z * T + 0.5 * Down.Z * T * T));
				++Seen;
				Stray += Off > 0.25 + 0.10 * Middle.Y ? 1 : 0;
				Has[static_cast<int>(Middle.Y - 0.5)] = true;
			}
			for (const bool bHas : Has) Bare += Frame > 1 && Now < Shut && !bHas ? 1 : 0;
		}
		Check("a hose: its spray keeps to the stream as she carries it along, and to the whole of it", Seen > 1000 && Stray == 0 && Bare == 0, Said("%.0f astray, %.0f bare", Stray, Bare));
		Check("a hose: nothing of it before it is known how fast she goes, few pieces, and gone when it is shut", Early == 0 && Most > 40 && Most < 260 && On.Draw(9.0, Eye) == 0, Said("at the most %.0f pieces, %.0f at first", Most, Early));
	}

	/** The sheet off one side of a ship's bow (BowSpray, the row seaspray): when each piece of it is born and how high it gets. */
	void CheckBow(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Off, On;
		Begin(Off, Recipe, false);
		Begin(On, Recipe, true);
		// (off her port bow as she runs along X at 14 metres a second)
		const Vec Stem(0.0, 2.0, 0.0), Out(0.3, 1.0, 0.0), Goes(14.0, 0.0, 0.0);
		constexpr double Top = 9.0;
		const bool bOff = Off.BowSpray(0.0, Stem, Out, Goes, Top), bNone = On.BowSpray(0.0, Stem, Out, Goes, 0.0), bLaid = On.BowSpray(0.0, Stem, Out, Goes, Top);
		const Battle::View Eye = Looking(Vec(20.0, 140.0, 12.0), Vec(20.0, 0.0, 6.0));
		int Most = 0, First = -1, Full = -1, Last = 0;
		double Up = 0.0, Ahead = -1e9, Astern = 0.0, Aside = 1e9;
		for (int Frame = 0; Frame < 600; ++Frame)
		{
			const double Now = Frame * Step;
			const std::vector<Column> All = Columns(On, On.Draw(Now, Eye));
			const int Here = static_cast<int>(All.size());
			First = First < 0 && Here > 0 ? Frame : First;
			Full = Here > Most ? Frame : Full;
			Most = std::max(Most, Here);
			Last = Here > 0 ? Frame : Last;
			for (const Column& C : All)
			{
				Up = std::max(Up, C.Head().Z);
				Ahead = std::max(Ahead, C.Foot().X - (Stem.X + Goes.X * Now));
				Astern = std::max(Astern, Stem.X + Goes.X * Now - C.Foot().X);
				Aside = std::min(Aside, C.Foot().Y - Stem.Y);
			}
		}
		Check("bow spray: nothing without the film, nor a sheet of no height", !bOff && !bNone && bLaid && Off.Draw(1.0, Eye) == 0);
		Check("bow spray: seven pieces at the most, one after another, down again within six seconds", Most >= 5 && Most <= 7 && First >= 0 && Full * Step > 0.5 && Last * Step < 6.0,
			std::to_string(Most) + " together, " + Said("from %.2f s, all of them at %.2f s", First * Step, Full * Step) + Said(", gone at %.1f s, highest picture %.1f m", Last * Step, Up));
		Check("bow spray: goes on with her and falls back along her side, never across her bow", Ahead < 3.0 && Astern > 4.0 && Aside > -1.0,
			Said("%.1f m before her stem, %.1f m behind it", Ahead, Astern));
		// (an eye before her bow looks along her side: there each piece moves out as it comes clear of her, so that her plates do
		// not cut it at a ruled line)
		Battle Kit;
		Begin(Kit, Recipe, true);
		Kit.BowSpray(0.0, Stem, Out, Goes, Top);
		auto MeanOut = [&Kit](double Now, const Vec& From)
		{
			const std::vector<Column> All = Columns(Kit, Kit.Draw(Now, Looking(From, Vec(14.0 * Now, 0.0, 6.0))));
			double Sum = 0.0;
			for (const Column& C : All)
			{
				Sum += C.Foot().Y;
			}
			return Sum / std::max<double>(1.0, static_cast<double>(All.size()));
		};
		const double Early = MeanOut(0.3, Vec(180.0, 20.0, 8.0)) - MeanOut(0.3, Vec(4.2, 160.0, 8.0));
		const double Late = MeanOut(2.0, Vec(180.0, 20.0, 8.0)) - MeanOut(2.0, Vec(28.0, 160.0, 8.0));
		Check("bow spray: clear of her plates to an eye that looks along her", std::fabs(Early) < 0.5 && Late > 0.8, Said("%.2f m further out at first, %.2f m at two seconds", Early, Late));
	}

	/** The smaller sheet where a wave strikes a ship's side (SideSpray, the rows seaspray and hullsea together). */
	void CheckSide(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Off, On;
		Begin(Off, Recipe, false);
		Begin(On, Recipe, true);
		// (off her port side as she runs along X at 14 metres a second)
		const Vec Side(0.0, 6.0, 0.0), Out(0.0, 1.0, 0.0), Goes(14.0, 0.0, 0.0);
		constexpr double Top = 4.0;
		const bool bOff = Off.SideSpray(0.0, Side, Out, Goes, Top), bNone = On.SideSpray(0.0, Side, Out, Goes, 0.0), bLaid = On.SideSpray(0.0, Side, Out, Goes, Top);
		const Battle::View Eye = Looking(Vec(0.0, 120.0, 10.0), Vec(0.0, 0.0, 4.0));
		int Most = 0, Last = 0;
		double Up = 0.0, With = 0.0, Inboard = 1e9, Outboard = -1e9;
		for (int Frame = 0; Frame < 360; ++Frame)
		{
			const double Now = Frame * Step;
			const std::vector<Column> All = Columns(On, On.Draw(Now, Eye));
			Most = std::max(Most, static_cast<int>(All.size()));
			Last = All.empty() ? Last : Frame;
			for (const Column& C : All)
			{
				Up = std::max(Up, C.Head().Z);
				Inboard = std::min(Inboard, C.Foot().Y - Side.Y);
				Outboard = std::max(Outboard, C.Foot().Y - Side.Y);
				With = std::max(With, C.Foot().X);
			}
		}
		const double Gone = Last * Step;
		Check("side spray: nothing without the film, nor a sheet of no height", !bOff && !bNone && bLaid && Off.Draw(1.0, Eye) == 0);
		Check("side spray: five pieces, over within four seconds", Most == 5 && Gone > 0.8 && Gone < 4.0, std::to_string(Most) + " pieces, " + Said("gone at %.1f s, highest picture %.1f m", Gone, Up));
		Check("side spray: off her plates and never through them, and left behind as she goes on", Inboard > -0.5 && Outboard > 0.5 && Outboard < Top && With < 0.9 * Goes.X * Gone + 1.2 * Top,
			Said("%.1f to %.1f m out from her side, ", Inboard, Outboard) + Said("%.0f m along while she goes %.0f", With, Goes.X * Gone));
	}

	/** A shell's column a few metres off a ship's side (Battle/SeaDeluge, Beside; StandsBeside): to an eye that looks along her
	 * the half of its picture toward her stood inside her, cut by her plates at a ruled line. */
	void CheckBeside(const FxLamps::JsonRecipe& Recipe)
	{
		SeaDeluge::Ship Her;
		Her.Heading = 0.5;
		Her.Speed = 14.0;
		Her.Long = 180.0;
		Her.Beam = 18.0;
		const double High = SeaDeluge::HighOf("sea_heavy"), Ax = std::sin(Her.Heading), Ay = std::cos(Her.Heading);
		// (a place so far ahead of her middle, and so far out to starboard of her middle line)
		auto Asked = [&](double Ahead, double Right, double& Out, double& Clear)
		{
			double X = 0.0, Y = 0.0;
			const bool bIs = SeaDeluge::Beside(Ahead * Ax + Right * Ay, Ahead * Ay - Right * Ax, High, Her, X, Y, Clear);
			Out = X * Ay - Y * Ax;
			return bIs;
		};
		double Right = 0.0, Left = 0.0, Off = 0.0, Port = 0.0, Struck = 0.0, None = 0.0, Ahead = 0.0;
		const bool bRight = Asked(20.0, 14.0, Right, Off), bLeft = Asked(-60.0, -17.0, Left, Port), bStruck = Asked(0.0, 3.0, None, Struck), bSoon = Asked(130.0, 14.0, Ahead, None);
		const bool bPast = Asked(-95.0, 14.0, None, None), bFar = Asked(0.0, 60.0, None, None), bNever = Asked(400.0, 14.0, None, None);
		Check("beside a ship: the way out from the side it stands off, and how far", bRight && bLeft && std::fabs(Right - 1.0) < 1e-9 && std::fabs(Left + 1.0) < 1e-9 && std::fabs(Off - 5.0) < 1e-9 && std::fabs(Port - 8.0) < 1e-9);
		Check("beside a ship: also one she steams up to while it stands, never one astern, far out or far ahead; one against her plates stands at them", bSoon && !bPast && !bFar && !bNever && bStruck && std::fabs(Struck) < 1e-9);

		Battle Plain, Kit;
		for (Battle* One : { &Plain, &Kit })
		{
			Begin(*One, Recipe, true);
			One->SetFilmFling(true);
		}
		// (her plates lie along X, five metres behind the first column; the second stands alone)
		constexpr double Clear = 5.0;
		const Vec By, Alone(300.0, 0.0, 0.0);
		Kit.StandsBeside(By, Vec(0.0, 1.0, 0.0), Clear);
		for (Battle* One : { &Plain, &Kit })
		{
			One->Shell(0.0, By, "sea_heavy", "water");
			One->Shell(0.0, Alone, "sea_heavy", "water");
		}
		double Square = 0.0, Other = 0.0, Reached = 0.0, Reaches = 0.0, Jump = 0.0, Was = 0.0;
		for (int Frame = 0; Frame < 240; ++Frame)
		{
			const double Now = Frame * Step;
			for (int Side = 0; Side < 2; ++Side)
			{
				const Battle::View Eye = Side == 0 ? Looking(Vec(0.0, 400.0, 20.0), Vec(0.0, 0.0, 20.0)) : Looking(Vec(-400.0, 0.0, 20.0), Vec(0.0, 0.0, 20.0));
				for (const float Film : { 5.0f, 9.0f })
				{
					const std::vector<Column> Were = Columns(Plain, Plain.Draw(Now, Eye), Film), Are = Columns(Kit, Kit.Draw(Now, Eye), Film);
					for (size_t K = 0; K < Were.size() && K < Are.size(); ++K)
					{
						const double Moved = (Are[K].Foot() - Were[K].Foot()).Length();
						if (Were[K].Foot().X > 150.0) Other = std::max(Other, Moved);
						else if (Side == 0) Square = std::max(Square, Moved);
						else if (Film == 5.0f && Were[K].Head().Z - Were[K].Foot().Z > 40.0)
						{
							// (three quarters of the picture's half is water)
							Reached = std::max(Reached, 0.375 * Were[K].Wide() - Were[K].Foot().Y - Clear);
							if (Now > 4.0) Reaches = std::max(Reaches, 0.375 * Are[K].Wide() - Are[K].Foot().Y - Clear);
							Jump = std::max(Jump, std::fabs(Moved - Was));
							Was = Moved;
						}
					}
					Square += Were.size() == Are.size() ? 0.0 : 1e3;
				}
			}
		}
		Check("beside a ship: to an eye square to her side it stands where it struck, and another column does everywhere", Square < 1e-3 && Other < 1e-3, Said("%.4f m, %.4f m", Square, Other));
		Check("beside a ship: to an eye that looks along her it has come clear of her plates, and not at a stroke", Reached > 3.0 && Reaches < 0.1 && Jump < 0.35, Said("%.1f m of it in her before, %.2f m now", Reached, Reaches) + Said(", %.2f m a frame at the most%.0s", Jump, 0.0));
	}

	void CheckLens(const FxLamps::JsonRecipe& Recipe)
	{
		double Closest = 0.0;
		Battle Kit;
		Begin(Kit, Recipe, true);
		Kit.Shell(0.0, Vec(), "sea_heavy", "water");
		double Was = -1.0, Jump = 0.0;
		for (int Frame = 0; Frame < 120; ++Frame)
		{
			// (the lens flies straight through it)
			const double Now = 1.0 + Frame * Step, Y = -60.0 + Frame;
			std::vector<Column> All = Columns(Kit, Kit.Draw(Now, Looking(Vec(0.0, Y, 14.0), Vec(0.0, Y + 100.0, 14.0))));
			// (without the low splashes round its foot, metres to the side of this lens)
			All.erase(std::remove_if(All.begin(), All.end(), [](const Column& C) { return C.Head().Z - C.Foot().Z < 40.0; }), All.end());
			const double Alpha = All.empty() ? 0.0 : All[0].Alpha();
			Closest = std::fabs(Y) < 4.0 ? std::max(Closest, Alpha) : Closest;
			Jump = Was >= 0.0 && Y <= 0.0 ? std::max(Jump, std::fabs(Alpha - Was)) : Jump;
			Was = Alpha;
		}
		Check("a column is never a sheet across the lens that comes into it", Closest <= 0.0 && Jump < 0.12, Said("%.2f of it there, %.3f a frame at most", Closest, Jump));
	}

	/** How much of its lowest and of its middle water a column, or what it flings out, still has (sea.column.foot_goes). */
	void CheckFoot(const FxLamps::JsonRecipe& Recipe)
	{
		FxLamps::JsonRecipe Whole = Recipe;
		LandJson::Json Zero;
		std::string Error;
		const bool bRead = LandJson::Parse("{\"sea\":{\"column\":{\"foot_goes\":0}}}", Zero, Error);
		Whole.Walk(Zero, "");
		const Battle::View Eye = Looking(Vec(0.0, -420.0, 12.0), Vec(0.0, 0.0, 20.0));
		bool bPlaces = bRead, bYoung = true;
		double Kept[2] = { 0.0, 0.0 }, Middle = 1.0, Jump = 0.0;
		for (const float Film : { 5.0f, 9.0f })
		{
			Battle Was, Is;
			for (Battle* Kit : { &Was, &Is })
			{
				Begin(*Kit, Kit == &Was ? Whole : Recipe, true);
				Kit->SetFilmFling(true);
				Kit->Shell(0.0, Vec(), "sea_heavy", "water");
			}
			std::map<long, double> Last; // (each told by its width, which does not change: two bursts are a moment apart)
			for (int Frame = 0; Frame < 500; ++Frame)
			{
				const double Now = Frame * Step;
				const int A = Was.Draw(Now, Eye), B = Is.Draw(Now, Eye);
				const std::vector<Column> Old = Columns(Was, A, Film), New = Columns(Is, B, Film);
				bPlaces = bPlaces && A == B && Old.size() == New.size();
				for (size_t I = 0; bPlaces && I < Old.size(); ++I)
				{
					const int Low = 4 * (1 + Old[I].Ring + Old[I].Ring / 8), Points = Is.PerPuff();
					for (int P = 0; P < Points; ++P)
					{
						bPlaces = bPlaces && (Old[I].Points[P] - New[I].Points[P]).Length() < 1.0e-9;
						bYoung = bYoung && (Now > 0.6 || Old[I].Colours[4 * P + 3] == New[I].Colours[4 * P + 3]);
					}
					// (told by the tallest: the low splashes round its foot are gone before it is)
					if (Old[I].Head().Z - Old[I].Foot().Z < 40.0 || Old[I].Colours[3] < 60)
					{
						continue;
					}
					const double Share = static_cast<double>(New[I].Colours[Low + 3]) / Old[I].Colours[Low + 3];
					double& Before = Last.try_emplace(std::lround(New[I].Wide() * 100.0), 1.0).first->second;
					Jump = std::max(Jump, std::fabs(Share - Before));
					Before = Share;
					Kept[Film > 5.0f ? 1 : 0] = Share;
					Middle = std::min(Middle, static_cast<double>(New[I].Colours[3]) / Old[I].Colours[3]);
				}
			}
		}
		Check("the foot of fallen water: laid where it was, and whole as it goes up", bPlaces && bYoung);
		Check("the foot of fallen water: most of it gone under the last mist, the column's and what it flung out", Kept[0] < 0.25 && Kept[1] < 0.25 && Kept[0] > 0.05, Said("%.2f and %.2f of it left", Kept[0], Kept[1]));
		Check("the foot of fallen water: its middle stays, and nothing goes at a stroke", Middle > 0.98 && Jump < 0.06, Said("%.2f, %.3f a frame at most", Middle, Jump));
	}

	void CheckOthers(const FxLamps::JsonRecipe& Recipe)
	{
		// (a row that does not stand: the land battle's howitzer in a river, and a bigger one)
		bool bSame = true, bNone = true;
		for (const char* Size : { "how105", "bomb" })
		{
			Battle Was, Is;
			Begin(Was, Recipe, false);
			Begin(Is, Recipe, true);
			const Battle::View Eye = Looking(Vec(0.0, -200.0, 10.0), Vec(0.0, 0.0, 5.0));
			Was.Shell(0.0, Vec(), Size, "water");
			Is.Shell(0.0, Vec(), Size, "water");
			for (int Frame = 0; Frame < 240; ++Frame)
			{
				const int A = Was.Draw(Frame * Step, Eye), B = Is.Draw(Frame * Step, Eye);
				bSame = bSame && A == B;
				bNone = bNone && Columns(Is, B).empty();
				for (size_t I = 0; bSame && I < static_cast<size_t>(A * Was.PerPuff()); ++I)
				{
					bSame = Was.Points()[I].X == Is.Points()[I].X && Was.Points()[I].Y == Is.Points()[I].Y && Was.Points()[I].Z == Is.Points()[I].Z;
				}
			}
		}
		Check("a row whose column does not stand is laid as it was", bSame && bNone);
	}

	/** A recorded battle's shells and near misses in the sea, out of the show that the scene plays them from. */
	void CheckBattle(const FxLamps::JsonRecipe& Recipe, const std::string& Path)
	{
		const std::string Name = Path.substr(Path.find_last_of('/') + 1);
		std::ifstream File(Path);
		std::stringstream Text;
		Text << File.rdbuf();
		SeaFeed::Recording Rec;
		std::string Error;
		if (!SeaFeed::ReadRecording(Text.str(), Rec, Error) || Rec.Views.empty())
		{
			Check(Name + " read", false, Error);
			return;
		}
		SeaShow::Show Show(Rec.Seed ? Rec.Seed : 239);
		Show.SetField(Rec.Board);
		Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
		const double Mid = Rec.Board.Size * 0.5;
		Show.Eye = SeaShow::Vec(Mid, Mid - 3000.0, 900.0);
		Show.Columns.Filmed(); // (as ASeaBattle does with the fling's film there)
		size_t Given = 0;
		auto TakeNext = [&]() { const SeaFeed::Frame& F = Rec.Views[Given++]; Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact); };
		TakeNext();
		// (the strips; the filmed columns; and those with what they fling out)
		Battle Kits[3];
		Begin(Kits[0], Recipe, false);
		Begin(Kits[1], Recipe, true);
		Begin(Kits[2], Recipe, true);
		Kits[2].SetFilmFling(true);
		double Took[3] = { 0.0, 0.0, 0.0 };
		long Laid[3] = { 0, 0, 0 };
		int Most[3] = { 0, 0, 0 }, Fell = 0, Shown = 0;
		bool bRange = true;
		Vec Watched(Mid, Mid, 0.0);
		const double Ends = Rec.Views.back().Head.T;
		for (double T = Rec.Views.front().Head.T; T <= Ends + 1e-6; T += 0.1)
		{
			while (Given < Rec.Views.size() && Rec.Views[Given - 1].Head.T <= T + 1e-9)
			{
				TakeNext();
			}
			Show.Advance(T);
			for (const SeaShow::Fx& E : Show.Effects)
			{
				const char* Row = E.Kind == SeaShow::FxKind::Splash ? SeaSplashRows::Shell(E.What, E.Size, true) : E.Kind == SeaShow::FxKind::NearMiss ? SeaSplashRows::NearMiss(E.What, true) : nullptr;
				if (!Row)
				{
					continue;
				}
				const Vec At(E.At.X, E.At.Y, 0.0);
				Kits[0].Shell(T, At, Row, "water");
				Kits[1].Shell(T, At, Row, "water");
				Kits[2].Shell(T, At, Row, "water");
				Fell += std::string(Row).rfind("sea_", 0) == 0 ? 1 : 0;
				Watched = At;
			}
			Show.Effects.clear();
			const Battle::View Eye = Looking(Watched + Vec(500.0, -700.0, 60.0), Watched);
			for (int K = 0; K < 3; ++K)
			{
				const std::clock_t From = std::clock(); // (the test's own time on the processor: by the wall's clock another program beside it made it fail)
				const int Puffs = Kits[K].Draw(T, Eye);
				Took[K] += 1000.0 * static_cast<double>(std::clock() - From) / CLOCKS_PER_SEC;
				Laid[K] += Puffs;
				Most[K] = std::max(Most[K], Puffs);
				for (const Column& C : Columns(Kits[K], Puffs))
				{
					Shown += K == 1 ? 1 : 0;
					bRange = bRange && K >= 1 && C.Film[1] >= 0.0f && C.Film[1] < 2.0f * Battle::WaterFrames && std::fabs(C.Film[2]) + C.Film[3] <= 1.0f && std::isfinite(C.Foot().Length()) && std::isfinite(C.Head().Length());
				}
			}
		}
		if (Fell == 0)
		{
			std::printf("       %s: nothing falls in the sea\n", Name.c_str());
			return;
		}
		char Say[200];
		std::snprintf(Say, sizeof(Say), "%d columns, %ld pieces, not %ld; at most %d a frame, not %d; %.0f ms in all, not %.0f", Fell, Laid[1], Laid[0], Most[1], Most[0], Took[1], Took[0]);
		Check(Name, Shown > 0 && bRange && Laid[1] <= Laid[0] && Most[1] <= Most[0] && Took[1] < 1.1 * Took[0] + 5.0, Say);
		std::snprintf(Say, sizeof(Say), "%ld pieces; at most %d a frame; %.0f ms in all", Laid[2], Most[2], Took[2]);
		Check(Name + ", with the water flung out: no dearer than the strips were", Laid[2] <= Laid[0] && Most[2] <= Most[0] && Took[2] < 1.2 * Took[0] + 10.0, Say);
		std::snprintf(Say, sizeof(Say), "%d at most of the kit's 3,000 pieces, %d columns at once, %d of %d shells found no room", Most[2], Show.Columns.Peak, Show.Columns.Refused, Show.Columns.Refused + Show.Columns.Given);
		Check(Name + ", in the filmed columns' room: under a third of the kit's, and most shells throw up their water, which two in three did not in the room as made",
			Most[2] <= 1000 && Show.Columns.Peak <= Show.Columns.Most && Show.Columns.Refused * 3 <= Show.Columns.Refused + Show.Columns.Given, Say);
	}
}

int main(int Count, char** Words)
{
	FxLamps::JsonRecipe Recipe;
	if (Count < 4 || !ReadRecipe(Words[1], Recipe) || !ReadRecipe(Words[2], Recipe) || !ReadRecipe(Words[3], Recipe))
	{
		std::printf("usage: sea_splash_test <battle-fx.json> <battle-fx-sea-splashes.json> <battle-fx-sea-torpedo.json> [recordings...]\n");
		return 2;
	}
	for (const Row& Of : {
		Row{ "sea_small", 10.0, 15.0, 3.0, 6.0, false }, Row{ "sea_light", 16.0, 24.0, 3.5, 8.0, false }, Row{ "sea_medium", 30.0, 42.0, 5.0, 10.0, false },
		Row{ "sea_heavy11", 40.0, 55.0, 6.0, 12.0, false }, Row{ "sea_heavy", 55.0, 75.0, 7.5, 14.5, false }, Row{ "sea_heavy18", 65.0, 85.0, 8.0, 15.5, false },
		Row{ "sea_bomb250", 32.0, 46.0, 5.0, 11.0, false }, Row{ "sea_torpedo", 46.0, 60.0, 5.5, 13.0, true } })
	{
		CheckRow(Recipe, Of);
		if (!Of.bTorpedo && Of.LeastM >= 14.0)
		{
			CheckFling(Recipe, Of);
		}
	}
	CheckSalvo(Recipe);
	CheckAboard(Recipe);
	CheckHose(Recipe);
	CheckSide(Recipe);
	CheckBow(Recipe);
	CheckBeside(Recipe);
	CheckLens(Recipe);
	CheckFoot(Recipe);
	CheckOthers(Recipe);
	for (int I = 4; I < Count; ++I)
	{
		CheckBattle(Recipe, Words[I]);
	}
	std::printf("sea_splash_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
