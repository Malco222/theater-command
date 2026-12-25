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
#include "Battle/SeaFeed.h"
#include "Battle/SeaShow.h"
#include "Battle/SeaSplashRows.h"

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

	std::vector<Column> Columns(const Battle& Kit, int Puffs)
	{
		std::vector<Column> All;
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(Puffs) && !Kit.Films().empty(); ++I)
		{
			if (Kit.Films()[I * Told] == 5.0f)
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
		size_t Given = 0;
		auto TakeNext = [&]() { const SeaFeed::Frame& F = Rec.Views[Given++]; Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact); };
		TakeNext();
		Battle Kits[2];
		Begin(Kits[0], Recipe, false);
		Begin(Kits[1], Recipe, true);
		double Took[2] = { 0.0, 0.0 };
		long Laid[2] = { 0, 0 };
		int Most[2] = { 0, 0 }, Fell = 0, Shown = 0;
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
				Fell += std::string(Row).rfind("sea_", 0) == 0 ? 1 : 0;
				Watched = At;
			}
			Show.Effects.clear();
			const Battle::View Eye = Looking(Watched + Vec(500.0, -700.0, 60.0), Watched);
			for (int K = 0; K < 2; ++K)
			{
				const auto From = std::chrono::steady_clock::now();
				const int Puffs = Kits[K].Draw(T, Eye);
				Took[K] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count();
				Laid[K] += Puffs;
				Most[K] = std::max(Most[K], Puffs);
				for (const Column& C : Columns(Kits[K], Puffs))
				{
					Shown += K;
					bRange = bRange && K == 1 && C.Film[1] >= 0.0f && C.Film[1] < 2.0f * Battle::WaterFrames && std::fabs(C.Film[2]) + C.Film[3] <= 1.0f && std::isfinite(C.Foot().Length()) && std::isfinite(C.Head().Length());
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
	}
	CheckSalvo(Recipe);
	CheckLens(Recipe);
	CheckOthers(Recipe);
	for (int I = 4; I < Count; ++I)
	{
		CheckBattle(Recipe, Words[I]);
	}
	std::printf("sea_splash_test: %d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
