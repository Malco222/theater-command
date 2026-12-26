// Smoke, dust and flung earth in the day's own light (release 2, the row daysmoke: LandDay::SmokeOf and the effects kit's
// SetDayLight), with the game's own recipe and the kit's own code, no engine. Run by run.sh.
//
//   - on a fair forenoon and a summer noon the light is a fair day's, one to the last bit, and so is every frame;
//   - under a closed sky it falls with the light on open ground, without a jump from one sky to the next, never to black; the
//     last sun turns it gold and no lower sun is asked for;
//   - a scene that asks for white has every frame to the byte as one that never asks;
//   - in a dull day every piece stands where it stood, as thick as it was; smoke and earth are darker, a shot's flash and
//     every lamp as bright as they were, and the hour is still day;
//   - the general's lens opens on a dark day by his height and by the light that is missing, never past a fair day's (the row darkdays);
//   - and it opens for a hillside turned away from a low sun by what that hillside lacks, never for flat ground;
//   - the clouds' shadows laid over a place (SunOver) have their clear disc there, wherever the wind has carried them.
//
//     land_day_smoke_test <battle-fx.json> <battle-fx-land-screen.json>
#include "../fx_lamps/fx_lamps_recipe.h"
#include "Battle/LandDay.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

	int Checks = 0, Failed = 0;

	void Check(const std::string& What, bool bPassed, const std::string& Why = "")
	{
		++Checks;
		Failed += bPassed ? 0 : 1;
		std::printf("  %s %s%s%s\n", bPassed ? "ok  " : "FAIL", What.c_str(), Why.empty() ? "" : ": ", Why.c_str());
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0)
	{
		char Text[240];
		std::snprintf(Text, sizeof(Text), How, A, B, C);
		return Text;
	}

	LandDay::Drift DriftOf(double SunUp, double Cover, double Overcast, double Snow = 0.0, double Tan = 0.0)
	{
		LandDay::Ask A;
		A.Cover = Cover;
		A.Overcast = Overcast;
		A.SunZ = std::sin(SunUp * 3.14159265358979323846 / 180.0);
		A.Snow = Snow;
		A.bLow = true;
		return LandDay::SmokeOf(LandDay::LampsOf(A), A.SunZ, Overcast, Tan);
	}

	void CheckDays()
	{
		bool bFair = true;
		for (const double Up_ : { 36.0, 45.0, 60.0 })
			for (const double Cover : { 0.1, 0.3, 0.5 })
			{
				const LandDay::Drift D = DriftOf(Up_, Cover, 0.0);
				bFair = bFair && D.Light[0] == 1.0 && D.Light[1] == 1.0 && D.Light[2] == 1.0 && D.Sun == 1.0;
			}
		Check("a fair day's smoke is as it was painted", bFair);
		double Jump = 0.0, Least = 9.0, Most = 0.0;
		for (const double Snow : { 0.0, 1.0 })
			for (double Up_ = 8.0; Up_ <= 60.0; Up_ += 4.0)
			{
				LandDay::Drift Last = DriftOf(Up_, 0.5, 0.0, Snow);
				for (int Step = 0; Step <= 100; ++Step)
				{
					const double Dull = Step / 100.0;
					const LandDay::Drift D = DriftOf(Up_, 0.5 + 0.35 * Dull, Dull, Snow);
					for (int C = 0; C < 3; ++C)
					{
						Jump = std::max(Jump, std::fabs(D.Light[C] - Last.Light[C]));
						Least = std::min(Least, D.Light[C]);
						Most = std::max(Most, D.Light[C]);
					}
					Last = D;
				}
			}
		Check("from a fair sky to a closed one without a jump, and never to black", Jump < 0.05 && Least > 0.25 && Most < 1.25, Said("%.3f the most a hundredth of the sky changes; %.2f to %.2f", Jump, Least, Most));
		const LandDay::Drift Winter = DriftOf(17.0, 0.85, 1.0, 1.0), Rain = DriftOf(25.0, 0.8, 1.0), Noon = DriftOf(60.0, 0.85, 1.0), Late = DriftOf(8.0, 0.15, 0.0), LateSnow = DriftOf(8.0, 0.15, 0.0, 1.0);
		Check("the lower the sun behind the cloud, the darker its smoke", Winter.Light[1] < Rain.Light[1] && Rain.Light[1] < Noon.Light[1] && Winter.Sun < 0.5,
			Said("a winter's %.2f, an autumn rain's %.2f, a summer deck's %.2f of a fair day's", Winter.Light[1], Rain.Light[1], Noon.Light[1]));
		Check("the last sun turns it gold, over snow half as much", Late.Light[0] > 1.1 * Late.Light[1] && Late.Light[2] < 0.85 * Late.Light[1] && LateSnow.Light[2] / LateSnow.Light[1] > Late.Light[2] / Late.Light[1] && Late.Sun == 1.0,
			Said("%.2f %.2f %.2f", Late.Light[0], Late.Light[1], Late.Light[2]));
		// (the desert's dust: with all of the gold it is taken for fire and turned yellow, with none it is gray before the sand)
		const LandDay::Drift Sand = DriftOf(8.0, 0.15, 0.0, 0.0, 1.0), SandNoon = DriftOf(45.0, 0.15, 0.0, 0.0, 1.0);
		const double Redder = Sand.Light[0] / Sand.Light[1], Yellower = Sand.Light[1] / Sand.Light[2];
		Check("over sand it is redder and hardly less blue, and at noon as painted", Redder > 1.05 && Redder < 1.12 && Yellower > 1.0 && Yellower < 1.05 && SandNoon.Light[0] == 1.0 && SandNoon.Light[2] == 1.0,
			Said("%.2f %.2f %.2f", Sand.Light[0], Sand.Light[1], Sand.Light[2]));
		// (a smoke round's white screen over sand has a cream of its own: between the dust's rosy third and the whole gold)
		const auto Whole = [](const LandDay::Drift& D, int Of, int By) { return D.Light[Of] * D.OnWhite[Of] / (D.Light[By] * D.OnWhite[By]); };
		const auto Plain = [](const LandDay::Drift& D) { return D.OnWhite[0] == 1.0 && D.OnWhite[1] == 1.0 && D.OnWhite[2] == 1.0; };
		Check("white smoke over sand in a low sun is a warm cream, elsewhere and at noon it has the light of all smoke", Whole(Sand, 0, 2) > 1.25 * Redder * Yellower && Whole(Sand, 0, 2) < 1.6 && Whole(Sand, 0, 1) > Redder && Whole(Sand, 1, 2) < 1.2
			&& Plain(Late) && Plain(Rain) && Plain(LateSnow) && Plain(Noon) && Plain(SandNoon), Said("red to blue %.2f, the dust's %.2f", Whole(Sand, 0, 2), Redder * Yellower));
	}

	struct Shot
	{
		std::vector<Vec> At;
		std::vector<uint8_t> Ink;
		std::vector<float> Film;
		std::vector<Battle::Lamp> Lit;
	};

	/** Forty seconds of a fight: shells, a gun, a screen and a burning wreck. Day: null never asks. */
	std::vector<Shot> Fight(const FxLamps::JsonRecipe& Recipe, const LandDay::Drift* Day)
	{
		std::vector<Shot> All;
		Battle Kit;
		Begin(Kit, Recipe, Vec(2.6, 1.2, 0.0));
		if (Day)
		{
			Kit.SetDayLight(TheaterFx::Rgb(static_cast<float>(Day->Light[0]), static_cast<float>(Day->Light[1]), static_cast<float>(Day->Light[2])), Day->Sun,
				TheaterFx::Rgb(static_cast<float>(Day->OnWhite[0]), static_cast<float>(Day->OnWhite[1]), static_cast<float>(Day->OnWhite[2])));
		}
		for (int Frame = 0; Frame < 240; ++Frame)
		{
			const double Now = Frame / 6.0;
			if (Frame == 0) Kit.Burn(Now, On(60.0, 20.0, 1.0), 2.6, 100.0, 1);
			if (Frame == 6) Kit.Screen(Now, On(0.0, 0.0), 18.0, 60.0, "canister", -1);
			if (Frame % 60 == 40) Kit.Shell(Now, On(40.0 - 0.1 * Frame, 30.0), "gun105", "field", false);
			if (Frame % 48 == 20) Kit.Muzzle(Now, On(-40.0, 10.0, 2.0), Vec(1.0, 0.1, 0.0).Unit(Vec(1.0, 0.0, 0.0)), "gun75", "earth", 75.0);
			Battle::View Eye = Frame % 2 ? Looking(Vec(-160.0, -100.0, 8.0), Vec(0.0, 0.0, 6.0)) : Looking(Vec(-30.0, -40.0, 3.0), Vec(0.0, 0.0, 3.0));
			// (as FBattleEffects::Ahead hands them)
			Eye.SmokeLight = Kit.DayLight();
			const float SunUp = static_cast<float>(Kit.DayOf(Eye.SmokeLight) * Kit.DaySun());
			Eye.SunLight = TheaterFx::Rgb(SunUp, SunUp, SunUp);
			const int Puffs = Kit.Draw(Now, Eye);
			const size_t Points = static_cast<size_t>(std::max(Puffs, 0)) * static_cast<size_t>(Kit.PerPuff());
			Shot One;
			One.At.assign(Kit.Points().data(), Kit.Points().data() + Points);
			One.Ink.assign(Kit.Colours().data(), Kit.Colours().data() + Points * 4);
			One.Film.assign(Kit.Films().data(), Kit.Films().data() + std::min(Kit.Films().size(), static_cast<size_t>(std::max(Puffs, 0)) * Battle::FilmTold));
			Battle::Lamp Lit[4];
			const int Lamps = Kit.Lamps(Now, Lit, 4, Kit.DayOf(Eye.SmokeLight));
			One.Lit.assign(Lit, Lit + std::max(Lamps, 0));
			All.push_back(std::move(One));
		}
		return All;
	}

	bool SamePlaces(const Shot& A, const Shot& B)
	{
		if (A.At.size() != B.At.size()) return false;
		for (size_t I = 0; I < A.At.size(); ++I)
			if (A.At[I].X != B.At[I].X || A.At[I].Y != B.At[I].Y || A.At[I].Z != B.At[I].Z) return false;
		return true;
	}

	bool SameLamps(const Shot& A, const Shot& B)
	{
		if (A.Lit.size() != B.Lit.size()) return false;
		for (size_t I = 0; I < A.Lit.size(); ++I)
			if (A.Lit[I].At.X != B.Lit[I].At.X || A.Lit[I].Col.R != B.Lit[I].Col.R || A.Lit[I].Col.G != B.Lit[I].Col.G) return false;
		return true;
	}

	void CheckSlopes()
	{
		// (the Tyrol's evening of the picture: the sun 16 degrees up in the west; an eye 20 m over a slope that falls to the east)
		const double Sun[3] = { -0.96, -0.04, 0.27 }, Open = 4.35, Shade = 0.54;
		const auto Takes = [&Sun](double Fall, double Way) {
			const double Eye[3] = { 500.0, 500.0, 500.0 * Fall + 20.0 }, Look[3] = { 500.0 + 100.0 * std::cos(Way), 500.0 + 100.0 * std::sin(Way), Eye[2] - 18.0 };
			return LandDay::SunTaken(Eye, Look, Sun, [Fall](double X, double) { return X * Fall; });
		};
		bool bFlat = true, bLess = true, bBounds = true;
		for (double Way = 0.0; Way < 6.3; Way += 0.1)
		{
			bFlat &= std::fabs(Takes(0.0, Way) - Sun[2]) < 1e-9 && LandDay::SlopeOpens(Takes(0.0, Way), Sun[2], Open, Shade, 0.0) < 1e-6;
			double Last = 0.0;
			for (double Fall = 0.4; Fall >= -0.4; Fall -= 0.02)
			{
				const double Is = LandDay::SlopeOpens(Takes(Fall, Way), Sun[2], Open, Shade, 0.0);
				bLess &= Fall > 1e-9 ? !(std::fabs(Is) > 0.0) : Is >= Last - 1e-9 && Is - Last < 0.12;
				Last = Is;
			}
		}
		for (double Taken = 0.0; Taken <= 1.0; Taken += 0.05)
			for (double Up2 = 0.05; Up2 <= 1.0; Up2 += 0.05)
				for (double Light = 1.0; Light <= 7.0; Light += 0.5)
					for (double Of = 0.3; Of <= 1.0; Of += 0.1)
					{
						const double Is = LandDay::SlopeOpens(Taken, Up2, Light, Of, 0.0);
						bBounds &= Is >= 0.0 && Is <= 0.8 && Is <= -std::log2(Of) + 1e-9 && !(std::fabs(LandDay::SlopeOpens(Taken, Up2, Light, Of, 1.0)) > 0.0) && (Taken < Up2 || !(std::fabs(Is) > 0.0));
						// (never brighter than a fair winter forenoon's flat ground)
						const double Left = Of + (1.0 - Of) * std::min(Taken / Up2, 1.0);
						bBounds &= !(Is > 0.0) || Light * Left * std::pow(2.0, Is) <= 4.2 + 1e-9;
					}
		Check("flat ground opens nothing for the slope, wherever he looks", bFlat);
		Check("a slope in the evening sun opens nothing, one turned from it the more the steeper, without a jump", bLess);
		Check("never past a fair day's light, never past what the sun gave, never over snow or under a closed sky", bBounds);
		const double Meadow = LandDay::SlopeOpens(0.09, Sun[2], Open, Shade, 0.0);
		Check("the Tyrol's meadow opens the lens by about half a stop", Meadow > 0.35 && Meadow < 0.6, Said("%.2f of a stop", Meadow));
	}

	void CheckSunOver()
	{
		// (where a point of the world reads the shadows' picture, as clouds_over of build_content.py says it, in repeats)
		const auto Reads = [](const double (&At)[3], const double (&Sun)[3], double Base, const double (&Drift)[2], const LandDay::Anchor& A, int K) {
			const double Climb = (Base - At[2]) / std::max(Sun[2], 0.15), Is = (At[K] + Sun[K] * Climb - Drift[K]) / LandDay::ShadeWide + (K == 0 ? A.U : A.V);
			return Is - std::floor(Is);
		};
		double Worst = 0.0, Rim = 0.0, Most = 0.0;
		for (int I = 0; I < 4000; ++I)
		{
			const double Up2 = 0.04 + 0.95 * std::fmod(I * 0.6180339887, 1.0), Way = I * 2.399963, Flat = std::sqrt(1.0 - Up2 * Up2);
			const double Sun[3] = { std::cos(Way) * Flat, std::sin(Way) * Flat, Up2 };
			const double Place[3] = { std::fmod(I * 731.7, 6000.0) - 1500.0, std::fmod(I * 391.3, 6000.0) - 1500.0, std::fmod(I * 17.9, 900.0) - 40.0 };
			const double Drift[2] = { (I % 5) * 1870.0 - 3000.0, (I % 7) * -911.0 }, Base = 900.0 + (I % 9) * 130.0;
			const LandDay::Anchor A = LandDay::SunOver(Place, Sun, Base, Drift);
			Most = std::max({ Most, std::fabs(A.U), std::fabs(A.V) });
			for (int K = 0; K < 2; ++K) Worst = std::max(Worst, std::fabs(Reads(Place, Sun, Base, Drift, A, K) - 0.5));
			// a man 200 m from it on the same level stands as far from the disc's middle
			const double Off[3] = { Place[0] + 200.0 * std::cos(I * 1.7), Place[1] + 200.0 * std::sin(I * 1.7), Place[2] };
			const double U = Reads(Off, Sun, Base, Drift, A, 0) - 0.5, V = Reads(Off, Sun, Base, Drift, A, 1) - 0.5;
			Rim = std::max(Rim, std::fabs(std::sqrt(U * U + V * V) * LandDay::ShadeWide - 200.0));
		}
		Check("the middle of the clouds' clear disc lies over the place asked for", Worst < 1e-9 && Most <= 0.5);
		Check("a man near the place stands in the sun with it", Rim < 1e-5 && LandDay::ShadeClear > 200.0);
		const double Same[3] = { 1160.0, 480.0, 30.0 }, High[3] = { 0.3, 0.5, 0.8 }, Still[2] = { 0.0, 0.0 };
		const LandDay::Anchor A = LandDay::SunOver(Same, High, 1200.0, Still);
		const double Under = (1160.0 + 0.3 * (1200.0 - 30.0) / 0.8) / 4000.0;
		Check("with no wind the shadows lie as they were laid before", !(std::fabs(A.U - (0.5 - (Under - std::floor(Under)))) > 0.0));
	}

	void CheckKit(const FxLamps::JsonRecipe& Recipe)
	{
		const LandDay::Drift White, Dull = DriftOf(17.0, 0.85, 1.0, 1.0);
		const std::vector<Shot> Never = Fight(Recipe, nullptr), Asked = Fight(Recipe, &White), Grey = Fight(Recipe, &Dull);
		bool bSame = true, bPlaces = true, bThick = true, bLamps = true;
		size_t Lit = 0;
		for (size_t F = 0; F < Never.size(); ++F)
		{
			bSame = bSame && SamePlaces(Never[F], Asked[F]) && Never[F].Ink == Asked[F].Ink && Never[F].Film == Asked[F].Film && SameLamps(Never[F], Asked[F]);
			bPlaces = bPlaces && SamePlaces(Never[F], Grey[F]);
			bLamps = bLamps && SameLamps(Never[F], Grey[F]);
			Lit += Never[F].Lit.size();
			for (size_t I = 3; I < Never[F].Ink.size() && I < Grey[F].Ink.size(); I += 4) bThick = bThick && Never[F].Ink[I] == Grey[F].Ink[I];
		}
		Check("a scene that asks for white draws every frame to the byte as one that never asks", bSame, Said("%.0f frames", static_cast<double>(Never.size())));
		Check("in a dull day every piece stands where it stood", bPlaces);
		Check("and is as thick as it was", bThick);
		Check("every lamp is as strong as it was", bLamps && Lit > 20, Said("%.0f lamps", static_cast<double>(Lit)));
		// (by what a piece shows: 0 a soft puff, 2 the filmed smoke, 3 a flame out of its film, 6 a shell burst)
		std::array<double, 12> Was{}, Is{}, Brighter{};
		std::array<long, 12> Count{};
		for (size_t F = 0; F < Never.size() && bPlaces; ++F)
		{
			const size_t Told = static_cast<size_t>(Battle::FilmTold), Pieces = Never[F].Film.size() / Told;
			const size_t Each = Pieces > 0 ? Never[F].At.size() / Pieces : 0;
			for (size_t P = 0; P < Pieces; ++P)
			{
				const size_t Kind = static_cast<size_t>(std::clamp(Never[F].Film[P * Told], 0.0f, 11.0f));
				++Count[Kind];
				for (size_t K = 0; K < Each; ++K)
				{
					const uint8_t* A = &Never[F].Ink[(P * Each + K) * 4];
					const uint8_t* B = &Grey[F].Ink[(P * Each + K) * 4];
					const auto Of = [](const uint8_t* C) { double S = 0.0; for (int I = 0; I < 3; ++I) S += std::pow(C[I] / 255.0, 2.2); return S * C[3] / 255.0; };
					Was[Kind] += Of(A);
					Is[Kind] += Of(B);
					Brighter[Kind] = std::max(Brighter[Kind], Of(B) - Of(A));
				}
			}
		}
		for (size_t K = 0; K < Was.size(); ++K)
			if (Count[K] > 0) std::printf("       pieces of kind %zu: %ld, light %.2f of a fair day's\n", K, Count[K], Is[K] / std::max(1e-9, Was[K]));
		Check("the filmed smoke is darker by about as much as the ground", Count[2] > 1000 && Is[2] / Was[2] > 0.2 && Is[2] / Was[2] < 0.7, Said("%.2f of a fair day's, the ground's light %.2f", Is[2] / std::max(1e-9, Was[2]), Dull.Light[1]));
		Check("flames burn as bright as ever", Count[3] > 100 && std::fabs(Is[3] / Was[3] - 1.0) < 0.02, Said("%.3f", Is[3] / std::max(1e-9, Was[3])));
		Check("and no smoke is brighter for a dull day", Brighter[2] < 0.02 && Brighter[6] < 0.02, Said("%.3f, %.3f", Brighter[2], Brighter[6]));
		// (a light on white smoke alone: only the screen's pieces take it, and they stand where they stood)
		LandDay::Drift Cream;
		Cream.OnWhite[0] = 1.12;
		Cream.OnWhite[2] = 0.86;
		const std::vector<Shot> Warm = Fight(Recipe, &Cream);
		bool bStands = true, bWarmer = true;
		std::array<long, 12> Turned{};
		for (size_t F = 0; F < Never.size(); ++F)
		{
			bStands = bStands && SamePlaces(Never[F], Warm[F]) && Never[F].Film == Warm[F].Film && SameLamps(Never[F], Warm[F]);
			const size_t Told = static_cast<size_t>(Battle::FilmTold), Pieces = Never[F].Film.size() / Told;
			for (size_t P = 0; P < Pieces && bStands; ++P)
			{
				const size_t Each = Never[F].At.size() / Pieces;
				const uint8_t *A = &Never[F].Ink[P * Each * 4], *B = &Warm[F].Ink[P * Each * 4];
				if (std::memcmp(A, B, Each * 4) == 0) continue;
				++Turned[static_cast<size_t>(std::clamp(Never[F].Film[P * Told], 0.0f, 11.0f))];
				bWarmer = bWarmer && B[0] >= A[0] && B[2] <= A[2] && B[3] == A[3];
			}
		}
		Check("a light on white smoke alone turns a screen's billows and nothing that is not smoke", bStands && bWarmer && Turned[2] > 1000 && Turned[2] < Count[2] && Turned[3] == 0 && Turned[6] == 0,
			Said("%.0f of %.0f filmed pieces", static_cast<double>(Turned[2]), static_cast<double>(Count[2])));
		Battle Kit;
		Begin(Kit, Recipe, Vec(1.0, 0.0, 0.0));
		Kit.SetDayLight(TheaterFx::Rgb(0.4f, 0.4f, 0.41f), 0.4);
		const double Hour = Kit.DayOf(Kit.DayLight());
		Kit.SetDayLight(TheaterFx::Rgb(std::nanf(""), 1.0f, 1.0f), std::nan(""));
		const bool bHeld = Kit.DayLight().R == 1.0f && Kit.DaySun() == 1.0;
		Kit.SetDayLight(TheaterFx::Rgb(0.4f, 0.4f, 0.41f), 0.4);
		Kit.Setup(&Recipe, &Ground, nullptr, 23);
		Check("a dull day is still day, no number is held to white, and a kit set up again is as made", Hour == 1.0 && bHeld && Kit.DayLight().G == 1.0f && Kit.DaySun() == 1.0, Said("the hour is day by %.2f", Hour));
	}

	/** The general's lens on a dark day (the row darkdays: LandDay::EyeOpens): opened by the light that is missing and by his
	 * height, never past a fair day, without a jump, and not at all on a fair day, near the ground or over whole snow. */
	void CheckLens()
	{
		bool bNone = true, bGrows = true, bSmooth = true;
		for (double High = -5.0; High <= 400.0; High += 1.0)
			for (double Open = 1.0; Open <= 6.5; Open += 0.25)
				for (double Snow = 0.0; Snow <= 1.0; Snow += 0.25)
				{
					const double Is = LandDay::EyeOpens(Open, 1.0, Snow, High);
					if (High <= 12.0 || Open >= 4.2 || Snow >= 1.0) bNone &= !(std::fabs(Is) > 0.0);
					bNone &= !(std::fabs(LandDay::EyeOpens(Open, 0.0, Snow, High)) > 0.0);
					bGrows &= Is >= 0.0 && LandDay::EyeOpens(Open + 0.25, 1.0, Snow, High) <= Is && LandDay::EyeOpens(Open, 0.8, Snow, High) <= Is
						&& LandDay::EyeOpens(Open, 1.0, Snow, High + 1.0) >= Is && LandDay::EyeOpens(Open, 1.0, Snow + 0.25, High) <= Is;
					bSmooth &= std::fabs(LandDay::EyeOpens(Open, 1.0, Snow, High + 1.0) - Is) < 0.03;
				}
		Check("under a clear sky, in a fair day's light, near the ground and over whole snow the lens is as it was", bNone);
		Check("the less light, the more cloud and the higher he stands, the more it opens; the more snow the less", bGrows);
		Check("it opens without a jump as he rises", bSmooth);
		// (every closed sky from the Nile to the Neva, in every month: brighter than it was, and still no fair day)
		bool bDarker = true, bHelps = true;
		double Dim = 0.0, June = 0.0;
		for (double Lat = 25.0; Lat <= 60.0; Lat += 5.0)
			for (int Month = 1; Month <= 12; ++Month)
			{
				LandDay::Ask Fair;
				Fair.bLow = true;
				Fair.Cover = 0.3;
				Fair.SunZ = LandDay::SunWay(Lat, Month, 11.0).Z;
				LandDay::Ask Dull = Fair;
				Dull.Overcast = 1.0;
				Dull.Cover = 0.85;
				const double Clear = LandDay::LampsOf(Fair).Whole, Closed = LandDay::LampsOf(Dull).Whole, Gives = LandDay::EyeOpens(Closed, 1.0, 0.0, 250.0);
				bDarker &= Closed * std::pow(2.0, Gives) <= Clear * 1.001;
				if (Closed < 3.0) bHelps &= Gives > 0.45;
				Dim = std::max(Dim, Gives);
				if (Month == 6 && Lat < 55.0) June = std::max(June, Gives);
			}
		Check("no closed sky gets brighter than its own month's fair day", bDarker);
		Check("a winter's or a late autumn's rain is seen into, June's clouds stay as they were", bHelps && Dim > 0.69 && !(June > 0.0), Said("the most %.2f stops, in June %.2f", Dim, June));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 3)
	{
		std::printf("land_day_smoke_test <battle-fx.json> <battle-fx-land-screen.json>\n");
		return 2;
	}
	FxLamps::JsonRecipe Recipe;
	if (!ReadRecipe(Argv[1], Recipe) || !ReadRecipe(Argv[2], Recipe)) return 2;
	CheckDays();
	CheckLens();
	CheckSunOver();
	CheckSlopes();
	CheckKit(Recipe);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed > 0 ? 1 : 0;
}
