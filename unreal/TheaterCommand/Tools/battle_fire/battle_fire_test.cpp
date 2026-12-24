// The land and air battles' fires as moving pictures (Effects/TheaterFxCore's SetFilmFires; the owner, 24 December 2026:
// "Can we have that same fire in air and land battles?"), on a script with the game's own recipe and the kit's own code, no
// engine.
//
//   - without SetFilmFires nothing of the kit changes: burning vehicles and a house on land, one put out, a bomber's engine
//     and a fighter's tank on fire in the air, seen from four eyes, laid to the byte as the kit laid them before (run.sh
//     holds the printed sum to golden-film-off.txt), and Films() is empty;
//   - on land every fire shows flames at every moment from its first seconds to its end, standing on its own seat, none
//     when it is put out, none that comes or goes at a stroke; and their pictures are told how much of the day there is, none
//     at night, for the sky's light lies in their smoke;
//   - in the air a burning engine's flame starts at the engine in every frame, however fast she goes and however few frames
//     there are, points aft, and is gone when the fire is; an aircraft that only smokes has none;
//   - the smoke of both is pictures too (the owner, the same night: "The smoke needs to be more realistic though", "The way it
//     interactions with fire"): on land it stands over the flames at every moment, begins inside them and is lit by them; in
//     the air it streams aft out of the flame, never forward over the aircraft, and the fire's glow on it is gone within
//     forty metres;
//   - both lay fewer pieces than the drawn tongues did;
//   - switched on, off and on in the middle of a fight, the fires go on burning either way, and nothing is told while off.
//
//     Tools/battle_fire/run.sh [out folder]
//     battle_fire_test <battle-fx.json>       (built with BATTLE_FIRE_BEFORE: the sum only, against a kit older than these fires)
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

	constexpr double Step = 1.0 / 30.0;

	// ---- On land: a tank that burns all through, one put out at 12 s, a house ----
	const Vec Tank(0.0, 0.0, 1.9), Hosed(30.0, -20.0, 1.9), House(-40.0, 25.0, 4.0);
	constexpr double TankWide = 2.0, HosedWide = 1.8, HouseWide = 7.0;

	const std::vector<Battle::View>& LandEyes()
	{
		static const std::vector<Battle::View> All = {
			Looking(Vec(-14.0, 3.0, 3.0), Vec(0.0, 0.0, 3.0)), // a man beside it
			Looking(Vec(-90.0, 40.0, 40.0), Vec(0.0, 0.0, 0.0)), // the general
			Looking(Vec(5.0, -60.0, 160.0), Vec(0.0, 0.0, 0.0)), // from high up
			Looking(Vec(900.0, 0.0, 60.0), Vec(0.0, 0.0, 5.0)), // the far side
		};
		return All;
	}

	void BeginLand(Battle& Kit, const FxLamps::JsonRecipe& Recipe)
	{
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.SetSoftContact(0.1);
		Kit.SetWind(Vec(2.6, 1.2, 0.0));
	}

	void LandScript(Battle& Kit, double Was, double Now)
	{
		if (Was < 0.0)
		{
			Kit.Burn(0.0, Tank, TankWide, 60.0, 1);
			Kit.Burn(0.0, Hosed, HosedWide, 60.0, 2);
			Kit.Burn(0.0, House, HouseWide, 60.0, 3);
		}
		if (Was < 12.0 && Now >= 12.0)
		{
			Kit.BurnOut(12.0, 2, 4.0, "water");
		}
	}

	// ---- In the air: a bomber's engine burns from 1 s to 16 s, a fighter's tank from 3 s, a third aircraft only smokes ----
	struct Flying
	{
		int Id;
		Vec From, Speed;
		double Span, Starts, Ends;
		const char* Kind;
		bool bBurns;
	};
	const std::vector<Flying>& Aircraft()
	{
		static const std::vector<Flying> All = {
			{ 11, Vec(0.0, 0.0, 5000.0), Vec(95.0, 0.0, 0.0), 31.0, 1.0, 16.0, "fire", true },
			{ 12, Vec(-50.0, 60.0, 5010.0), Vec(130.0, 10.0, -25.0), 10.5, 3.0, 1.0e9, "fuel", true },
			{ 13, Vec(20.0, -70.0, 4990.0), Vec(95.0, 0.0, 0.0), 31.0, 1.0, 1.0e9, "smoke", false },
		};
		return All;
	}

	Vec PlaceOf(const Flying& A, double Now)
	{
		return A.From + A.Speed * Now + Vec(0.0, 6.0 * std::sin(0.4 * Now), 0.0);
	}

	Vec CarryOf(const Flying& A, double Now)
	{
		return A.Speed + Vec(0.0, 2.4 * std::cos(0.4 * Now), 0.0);
	}

	Battle::View AirEye(double Now, int Which)
	{
		const Vec At = PlaceOf(Aircraft()[0], Now);
		const Vec Off = Which == 0 ? Vec(5.0, -45.0, 8.0) : Which == 1 ? Vec(-70.0, 5.0, 12.0) : Which == 2 ? Vec(80.0, 12.0, -5.0) : Vec(-300.0, 500.0, 200.0);
		return Looking(At + Off, At);
	}

	void BeginAir(Battle& Kit, const FxLamps::JsonRecipe& Recipe)
	{
		Kit.Setup(&Recipe, &Ground, nullptr, 29);
		Kit.SetSrgbBytes(true);
	}

	void AirScript(Battle& Kit, double Was, double Now)
	{
		for (const Flying& A : Aircraft())
		{
			if (Was < A.Starts && Now >= A.Starts)
			{
				Kit.TrailStart(Now, A.Id, PlaceOf(A, Now), CarryOf(A, Now), A.Kind, A.Span, 1);
			}
			else if (Now >= A.Starts && Now < A.Ends)
			{
				Kit.TrailMove(Now, A.Id, PlaceOf(A, Now), CarryOf(A, Now));
			}
			else if (Was < A.Ends && Now >= A.Ends)
			{
				Kit.TrailStop(A.Id);
			}
		}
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

	/** Both scripts as the kit lays them with no filmed fires asked for: every point and colour of every frame, one sum. */
	void PrintPlainSum(const FxLamps::JsonRecipe& Recipe)
	{
		Battle Land, Air;
		BeginLand(Land, Recipe);
		BeginAir(Air, Recipe);
		uint64_t Sum = 14695981039346656037ull;
		long Laid = 0;
		double Was = -1.0;
		for (int Frame = 0; Frame < 900; ++Frame)
		{
			const double Now = Frame * Step;
			LandScript(Land, Was, Now);
			AirScript(Air, Was, Now);
			Was = Now;
			for (Battle* Kit : { &Land, &Air })
			{
				const int Puffs = Kit->Draw(Now, Kit == &Land ? LandEyes()[static_cast<size_t>(Frame) % LandEyes().size()] : AirEye(Now, Frame % 4));
				Laid += Puffs;
				const size_t Points = static_cast<size_t>(Puffs) * static_cast<size_t>(Kit->PerPuff());
				for (size_t I = 0; I < Points; ++I)
				{
					const Vec& P = Kit->Points()[I];
					const double Three[3] = { P.X, P.Y, P.Z };
					Sum = Folded(Sum, Three, sizeof(Three));
				}
				Sum = Folded(Sum, Kit->Colours().data(), Points * 4);
			}
		}
		std::printf("without filmed fires: %ld pieces laid in 900 frames of each, sum %016llx\n", Laid, static_cast<unsigned long long>(Sum));
	}
}

#ifndef BATTLE_FIRE_BEFORE
namespace
{
	int Failed = 0, Checks = 0;

	std::string FxText(double V)
	{
		char Text[40];
		std::snprintf(Text, sizeof(Text), "%.2f", V);
		return Text;
	}

	void Check(const char* What, bool bPassed, const std::string& Why = "")
	{
		++Checks;
		Failed += bPassed ? 0 : 1;
		std::printf("  %s %s%s%s\n", bPassed ? "ok  " : "FAIL", What, Why.empty() ? "" : ": ", Why.c_str());
	}

	/** One laid piece of a frame that shows a picture: which kind, its foot's or root's middle, its far edge's, how much of it is seen. */
	struct Flame
	{
		float Kind, Picture;
		Vec Foot, Far;
		int Seen;
		float ByDay;
	};

	/** One laid piece of smoke out of the filmed column: its middle, from there to the middle of its picture's top edge, how much of it is seen, how brightly the fire lights it. */
	struct Billow
	{
		Vec Middle, Up;
		int Seen;
		float Glow;
	};

	/** The flames of the last Draw; bSound false if a point is no number, or a piece is told what it should not be. */
	std::vector<Flame> FlamesOf(const Battle& Kit, int Puffs, bool& bSound, std::vector<Billow>* Smoke = nullptr)
	{
		constexpr size_t Told = Battle::FilmTold;
		std::vector<Flame> All;
		if (Smoke)
		{
			Smoke->clear();
		}
		const size_t Each = static_cast<size_t>(Kit.PerPuff());
		for (size_t I = 0; I < static_cast<size_t>(Puffs); ++I)
		{
			const Vec* P = &Kit.Points()[I * Each];
			for (size_t K = 0; K < Each; ++K)
			{
				bSound = bSound && std::isfinite(P[K].X) && std::isfinite(P[K].Y) && std::isfinite(P[K].Z);
			}
			const float* Film = &Kit.Films()[I * Told];
			if (Film[0] == 0.0f)
			{
				bSound = bSound && Film[1] == 0.0f;
				continue;
			}
			if (Film[0] == 2.0f)
			{
				bSound = bSound && Film[1] >= 0.0f && Film[1] < 2.0f * Battle::FilmFrames && std::fabs(Film[2]) <= 1.0f && Film[3] >= 0.0f && std::fabs(Film[2]) + Film[3] <= 1.0f
					&& Film[4] >= 0.0f && Film[4] < 1.0f && Film[5] >= 0.0f && Film[5] <= 1.0f;
				Vec Middle, Top;
				int Tops = 0;
				for (size_t K = 0; K < Each; ++K)
				{
					double U = 0.5, V = 0.5;
					Kit.FilmSpot(static_cast<int>(K), U, V);
					Middle = Middle + P[K] * (1.0 / static_cast<double>(Each));
					Top = Top + (V == 0.0 ? P[K] : Vec());
					Tops += V == 0.0 ? 1 : 0;
				}
				if (Smoke)
				{
					Smoke->push_back({ Middle, Top * (1.0 / std::max(Tops, 1)) - Middle, Kit.Colours()[I * Each * 4 + 3], Film[5] });
				}
				continue;
			}
			bSound = bSound && (Film[0] == 3.0f || Film[0] == 4.0f) && Film[1] >= 0.0f && Film[1] < Battle::FilmFrames
				&& Film[2] >= 0.0f && Film[2] <= 1.0f && (Film[0] == 3.0f || Film[2] == 1.0f) && Film[3] == 0.0f && Film[4] == 0.0f && Film[5] == 0.0f;
			// (land: foot to top, v 1 to 0. Air: root to tip, u 0 to 1)
			Vec Foot, Far;
			int Feet = 0, Tops = 0;
			for (size_t K = 0; K < Each; ++K)
			{
				double U = 0.5, V = 0.5;
				Kit.FilmSpot(static_cast<int>(K), U, V);
				const bool bAir = Film[0] == 4.0f;
				if (bAir ? U == 0.0 : V == 1.0)
				{
					Foot = Foot + P[K];
					++Feet;
				}
				if (bAir ? U == 1.0 : V == 0.0)
				{
					Far = Far + P[K];
					++Tops;
				}
			}
			All.push_back({ Film[0], Film[1], Foot * (1.0 / std::max(Feet, 1)), Far * (1.0 / std::max(Tops, 1)), Kit.Colours()[I * Each * 4 + 3], Film[2] });
		}
		return All;
	}

	void CheckLand(const FxLamps::JsonRecipe& Recipe)
	{
		std::printf("land\n");
		Battle Kit, Plain;
		BeginLand(Kit, Recipe);
		BeginLand(Plain, Recipe);
		Check("a kit not asked for filmed fires has none", !Kit.HasFilm() && Kit.Films().empty());
		Kit.SetFilmFires(true, false);
		struct Fire
		{
			Vec At;
			double Wide, From, To, Gone;
			int Fewest = 1000, After = 0, Smoky = 1000;
			double Stray = 0.0, Off = 0.0, Lit = 0.0, Lowest = 1.0e9;
		};
		Fire Fires[3] = { { Tank, TankWide, 1.5, 30.0, 1.0e9 }, { Hosed, HosedWide, 1.5, 12.0, 24.0 }, { House, HouseWide, 1.5, 30.0, 1.0e9 } };
		bool bSound = true;
		long Asked = 0, AskedPlain = 0;
		double Jump = 0.0, Was = -1.0;
		std::vector<double> Before(LandEyes().size(), -1.0);
		std::vector<Billow> Smoke;
		int ByHour[3] = {0, 0, 0}; // (flames told right by day, at dawn and at night, and -1000 for a wrong one)
		for (int Frame = 0; Frame < 900; ++Frame)
		{
			const double Now = Frame * Step;
			LandScript(Kit, Was, Now);
			LandScript(Plain, Was, Now);
			for (int Hour = 0; Frame == 300 && Hour < 3; ++Hour)
			{
				Battle::View Eye = LandEyes()[1];
				const float Sky[3] = { 1.0f, 0.64f, 0.2f };
				Eye.SmokeLight = TheaterFx::Rgb(Sky[Hour], Sky[Hour], Sky[Hour]);
				for (const Flame& Each : FlamesOf(Kit, Kit.Draw(Now, Eye), bSound))
				{
					const bool bRight = Hour == 0 ? Each.ByDay == 1.0f : Hour == 1 ? Each.ByDay > 0.3f && Each.ByDay < 0.7f : Each.ByDay == 0.0f;
					ByHour[Hour] += bRight ? 1 : -1000;
				}
			}
			Was = Now;
			for (size_t Eye = 0; Eye < LandEyes().size(); ++Eye)
			{
				const std::vector<Flame> Flames = FlamesOf(Kit, Kit.Draw(Now, LandEyes()[Eye]), bSound, &Smoke);
				Asked += Kit.PuffsAsked();
				Plain.Draw(Now, LandEyes()[Eye]);
				AskedPlain += Plain.PuffsAsked();
				double Strength = 0.0;
				for (Fire& F : Fires)
				{
					int Here = 0;
					for (const Flame& Each : Flames)
					{
						const double Aside = std::hypot(Each.Foot.X - F.At.X, Each.Foot.Y - F.At.Y);
						if (Aside > 15.0)
						{
							continue;
						}
						Here += Each.Seen > 20 ? 1 : 0;
						F.Stray = std::max(F.Stray, Aside / F.Wide);
						F.Off = std::max(F.Off, std::fabs(Each.Foot.Z - F.At.Z));
					}
					int Over = 0;
					for (const Billow& Each : Smoke)
					{
						// (over it, and as high again as it is wide: what hangs down the wind is another's to count)
						if (std::hypot(Each.Middle.X - F.At.X, Each.Middle.Y - F.At.Y) > 3.0 * F.Wide || Each.Middle.Z > F.At.Z + 8.0 * F.Wide)
						{
							continue;
						}
						Over += Each.Seen > 60 ? 1 : 0;
						F.Lit = std::max(F.Lit, static_cast<double>(Each.Glow));
						F.Lowest = std::min(F.Lowest, (Each.Middle.Z - F.At.Z) / F.Wide);
					}
					if (Eye == 1)
					{
						F.Smoky = Now > F.From + 2.5 && Now < F.To ? std::min(F.Smoky, Over) : F.Smoky;
						F.Fewest = Now > F.From && Now < F.To ? std::min(F.Fewest, Here) : F.Fewest;
						F.After = Now > F.Gone ? std::max(F.After, Here) : F.After;
					}
				}
				for (const Flame& Each : Flames)
				{
					Strength += Each.Seen / 255.0;
				}
				if (Eye == 1 && Now > 3.0 && Before[Eye] >= 0.0)
				{
					Jump = std::max(Jump, std::fabs(Strength - Before[Eye]));
				}
				Before[Eye] = Strength;
			}
		}
		Check("every point is a number, every flame a picture of the sheet, no other piece told one", bSound);
		Check("the tank, the one to be put out and the house show a flame in every frame of their burning", Fires[0].Fewest >= 1 && Fires[1].Fewest >= 1 && Fires[2].Fewest >= 1);
		Check("the house, seven metres of fire, shows more than one", Fires[2].Fewest >= 2);
		Check("each flame's foot stays on its own fire", Fires[0].Stray < 0.8 && Fires[1].Stray < 0.8 && Fires[2].Stray < 0.8);
		Check("and at its height: none floats, none sinks out of sight", Fires[0].Off < 0.6 && Fires[1].Off < 0.8 && Fires[2].Off < 1.0);
		Check("put out, its flames are gone", Fires[1].After == 0);
		Check("each has its filmed smoke over it in every frame of its burning", Fires[0].Smoky >= 1 && Fires[1].Smoky >= 1 && Fires[2].Smoky >= 1);
		Check("which begins above the fire's seat, inside the flames' own smoke", Fires[0].Lowest > 0.3 && Fires[1].Lowest > 0.3 && Fires[2].Lowest > 0.3);
		Check("and is lit by the fire under it", Fires[0].Lit > 0.2 && Fires[1].Lit > 0.2 && Fires[2].Lit > 0.2);
		// (of all the flames in sight together, frame to frame: one whole flame put in or taken out would make near 1)
		Check("no flame comes or goes at a stroke", Jump < 0.6);
		Check("by day all of the sky's light lies in their smoke, at dawn some, at night none", ByHour[0] > 0 && ByHour[1] > 0 && ByHour[2] > 0);
		Check("fewer pieces than the drawn tongues", Asked < AskedPlain);
	}

	void CheckAir(const FxLamps::JsonRecipe& Recipe, double Every, const char* What)
	{
		std::printf("air, %s\n", What);
		Battle Kit, Plain;
		BeginAir(Kit, Recipe);
		BeginAir(Plain, Recipe);
		Kit.SetFilmFires(false, true);
		bool bSound = true, bAlways = true, bAft = true, bNone = true, bGone = true;
		long Asked = 0, AskedPlain = 0;
		bool bSmokes = true, bSmokeAft = true, bPlain = true;
		double Off = 0.0, Longest = 0.0, Was = -1.0, Ahead = 0.0, Lit = 0.0, LitFar = 0.0;
		std::vector<Billow> Smoke;
		for (int Frame = 0; Frame * Every < 25.0; ++Frame)
		{
			const double Now = Frame * Every;
			AirScript(Kit, Was, Now);
			AirScript(Plain, Was, Now);
			Was = Now;
			for (int Eye = 0; Eye < 4; ++Eye)
			{
				const Battle::View View = AirEye(Now, Eye);
				const std::vector<Flame> Flames = FlamesOf(Kit, Kit.Draw(Now, View), bSound, &Smoke);
				Asked += Kit.PuffsAsked();
				Plain.Draw(Now, View);
				AskedPlain += Plain.PuffsAsked();
				int Mine[3] = { 0, 0, 0 };
				for (const Flame& Each : Flames)
				{
					size_t Nearest = 0;
					double Best = 1.0e9;
					for (size_t K = 0; K < Aircraft().size(); ++K)
					{
						const double Away = (Each.Foot - PlaceOf(Aircraft()[K], Now)).Length();
						if (Away < Best)
						{
							Best = Away;
							Nearest = K;
						}
					}
					++Mine[Nearest];
					Off = std::max(Off, Best);
					const Vec Aft = CarryOf(Aircraft()[Nearest], Now).Unit(Vec(1.0, 0.0, 0.0)) * -1.0;
					const Vec Run = Each.Far - Each.Foot;
					Longest = std::max(Longest, Run.Length());
					// (seen from right behind or ahead it is held open a little: Eye 0 and 3 see it from the side)
					bAft = bAft && (Eye == 1 || Eye == 2 || Run.Unit(Aft).Dot(Aft) > 0.97);
				}
				int Behind[3] = { 0, 0, 0 };
				for (const Billow& Each : Smoke)
				{
					// (whose it is: the one whose own path back it hangs nearest to)
					size_t Nearest = 0;
					double Best = 1.0e9, Back = 0.0;
					for (size_t K = 0; K < Aircraft().size(); ++K)
					{
						const Vec Aft = CarryOf(Aircraft()[K], Now).Unit(Vec(1.0, 0.0, 0.0)) * -1.0;
						const Vec From = Each.Middle - PlaceOf(Aircraft()[K], Now);
						const double Along = From.Dot(Aft), Beside = (From - Aft * Along).Length();
						if (Beside < Best)
						{
							Best = Beside;
							Nearest = K;
							Back = Along;
						}
					}
					bPlain = bPlain && Aircraft()[Nearest].bBurns;
					const Vec Aft = CarryOf(Aircraft()[Nearest], Now).Unit(Vec(1.0, 0.0, 0.0)) * -1.0;
					Behind[Nearest] += Back < 80.0 && Each.Seen > 100 ? 1 : 0;
					if (Now < Aircraft()[Nearest].Ends)
					{
						// (its smoke fills the picture's middle seven tenths)
						Ahead = std::max(Ahead, Each.Seen > 25 ? 0.7 * std::fabs(Each.Up.Dot(Aft)) - Back : 0.0);
					}
					(Back < 40.0 ? Lit : LitFar) = std::max(Back < 40.0 ? Lit : LitFar, static_cast<double>(Each.Glow));
					bSmokeAft = bSmokeAft && (Eye == 1 || Eye == 2 || Back > 80.0 || Each.Up.Unit(Aft).Dot(Aft) > (Eye == 0 ? 0.9 : 0.8)); // (Eye 3 sees her going half away)
				}
				for (size_t K = 0; K < Aircraft().size(); ++K)
				{
					const Flying& A = Aircraft()[K];
					if (A.bBurns && Now > A.Starts + 2.0 && Now < A.Ends && (Eye == 0 || Eye == 3) && (PlaceOf(A, Now) - AirEye(Now, 0).Eye).Length() < 450.0)
					{
						// (one farther off lays the long soft lengths of the far form alone)
						bSmokes = bSmokes && Behind[K] >= 1;
					}
					if (!A.bBurns)
					{
						bNone = bNone && Mine[K] == 0;
					}
					else if (Now > A.Starts + 0.5 && Now < A.Ends)
					{
						const bool bInFront = (PlaceOf(A, Now) - View.Eye).Dot(View.Forward) > 0.0; // (one behind the eye is not laid)
						bAlways = bAlways && (!bInFront || Mine[K] >= 1);
					}
					else if (Now < A.Starts || Now > A.Ends + 0.5)
					{
						bGone = bGone && Mine[K] == 0;
					}
				}
			}
		}
		Check("every point is a number, every flame a picture of the sheet, no other piece told one", bSound);
		Check("each burning aircraft trails a flame in every frame", bAlways);
		Check("it starts at the engine", Off < 0.01);
		Check("and streams aft", bAft);
		Check("no longer than four spans of the fighter", Longest > 5.0 && Longest < 42.0);
		Check("none before the fire or after it", bGone);
		Check("an aircraft that only smokes has none", bNone);
		Check("filmed smoke streams from each burning one in every frame", bSmokes);
		Check("its pictures' tops point aft", bSmokeAft);
		Check("it hardly reaches forward of the engine", Ahead < 3.0, FxText(Ahead));
		Check("the fire lights it at its beginning", Lit > 0.1);
		Check("and no more forty metres on", LitFar < 0.05, FxText(LitFar));
		Check("and an aircraft that only smokes trails the soft strip it had", bPlain);
		Check("fewer pieces than the drawn tongues", Asked < AskedPlain);
	}

	void CheckSwitched(const FxLamps::JsonRecipe& Recipe)
	{
		std::printf("switched on, off and on in the middle\n");
		Battle Land, Air, PlainLand, PlainAir;
		for (Battle* Kit : { &Land, &PlainLand })
		{
			BeginLand(*Kit, Recipe);
		}
		for (Battle* Kit : { &Air, &PlainAir })
		{
			BeginAir(*Kit, Recipe);
		}
		bool bSound = true, bOn = false, bToldOff = false, bLandBurns = true, bAirBurns = true, bLikePlain = true, bSmokes = true;
		std::vector<Billow> LandSmoke, AirSmoke;
		double Was = -1.0;
		for (int Frame = 0; Frame < 840; ++Frame)
		{
			const double Now = Frame * Step;
			const bool bWant = (Now >= 5.0 && Now < 10.0) || Now >= 20.0;
			if (bWant != bOn)
			{
				bOn = bWant;
				Land.SetFilmFires(bOn, false);
				Air.SetFilmFires(false, bOn);
			}
			LandScript(Land, Was, Now);
			LandScript(PlainLand, Was, Now);
			AirScript(Air, Was, Now);
			AirScript(PlainAir, Was, Now);
			Was = Now;
			const int OnLand = Land.Draw(Now, LandEyes()[1]), InAir = Air.Draw(Now, AirEye(Now, 0));
			const int OnLandPlain = PlainLand.Draw(Now, LandEyes()[1]), InAirPlain = PlainAir.Draw(Now, AirEye(Now, 0));
			if (!bOn)
			{
				bToldOff = bToldOff || !Land.Films().empty() || !Air.Films().empty();
				// (five seconds after it is off the drawn tongues burn as thick as in a fight that never had pictures)
				if (Now > 15.0 && Now < 20.0)
				{
					bLikePlain = bLikePlain && OnLand > OnLandPlain * 7 / 10 && InAir > InAirPlain * 7 / 10;
				}
				continue;
			}
			// (a second after it is on, both burn as pictures)
			const size_t Flames = FlamesOf(Land, OnLand, bSound, &LandSmoke).size(), Streams = FlamesOf(Air, InAir, bSound, &AirSmoke).size();
			if (Now > 21.5 || (Now > 6.5 && Now < 10.0))
			{
				bLandBurns = bLandBurns && Flames >= 2;
				bAirBurns = bAirBurns && Streams >= 1;
				bSmokes = bSmokes && !LandSmoke.empty() && !AirSmoke.empty();
			}
		}
		Check("every point is a number, every flame a picture of the sheet, no other piece told one", bSound);
		Check("while it is off nothing is told", !bToldOff);
		Check("while it is on the land's fires show pictures, each time", bLandBurns);
		Check("and the air's", bAirBurns);
		Check("and both their smoke", bSmokes);
		Check("off again, the drawn tongues burn as they would have", bLikePlain);
	}
}
#endif

int main(int Args, char** Arg)
{
	FxLamps::JsonRecipe Recipe;
	if (Args < 2 || !ReadRecipe(Arg[1], Recipe))
	{
		std::printf("battle_fire_test <battle-fx.json>\n");
		return 2;
	}
	PrintPlainSum(Recipe);
#ifndef BATTLE_FIRE_BEFORE
	CheckLand(Recipe);
	CheckAir(Recipe, Step, "thirty frames a second");
	CheckAir(Recipe, 0.2, "five frames a second");
	CheckSwitched(Recipe);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
#else
	return 0;
#endif
}
