// A broadside true to life (Battle/SeaBroadside.h, the effects kit's GunBlast by battle-fx-sea-broadside.json, and the
// figures in Battle/SEA-BROADSIDE.md), no engine:
//
//   - the lean: by class of ship and turrets fired, about a degree, away from her guns, level again within two rolls, the
//     same at any frame rate, mirrored to port, nothing dead ahead, and never past MostLean however her salvos fall;
//   - the guns: back and out in the true time, one turret a few hundredths of a second after another;
//   - the blast: its rows by the cube root of the powder; with the film a ball that burns out within a second into its own
//     smoke, white water under it that stays on the sea and falls back, few pieces far off, and a line of battleships held
//     to the most a second; without the film, or without the overlay, every frame as it was to the byte;
//   - the camera: for every recording that has a broadside, on the side she fires to, off her bow or her quarter, low, clear
//     of the fire, with the ship and the blast in the picture, and no other ship between;
//   - anti-aircraft bursts over the fleet: black, then grey and pulled apart down the wind, none a round dot, and in every
//     recording few enough for the kit's room;
//   - that the scene (Battle/SeaBattle.cpp) asks this core for each of them, and only under the switch.
//
//     Tools/sea_broadside/run.sh [out folder]
//     broadside_test <the project's folder> [recording.json ...]
#include "../fx_lamps/fx_lamps_recipe.h"
#include "Battle/SeaBroadside.h"
#include "Battle/SeaFeed.h"
#include "Battle/SeaShow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	using TheaterFx::Battle;
	using TheaterFx::Vec;

	int Failed = 0;
	void Check(bool bOk, const std::string& What, const std::string& Measured = std::string())
	{
		std::printf("  %s %s%s%s\n", bOk ? "ok  " : "FAIL", What.c_str(), Measured.empty() ? "" : ": ", Measured.c_str());
		Failed += bOk ? 0 : 1;
	}
	std::string Say(const char* Form, double A, double B = 0.0, double C = 0.0, double D = 0.0)
	{
		char Text[256];
		std::snprintf(Text, sizeof(Text), Form, A, B, C, D);
		return Text;
	}
	std::string ReadAll(const std::string& Path)
	{
		std::ifstream File(Path, std::ios::binary);
		std::stringstream Text;
		Text << File.rdbuf();
		return Text.str();
	}

	// ---- The lean ----

	struct Leant
	{
		double Peak = 0.0, PeakAt = 0.0, Fastest = 0.0, After2 = 0.0; // (After2: the most she leans past two of her rolls)
	};
	/** Her broadside of so many turrets of so many she has, at Bearing, a frame every Step seconds. */
	Leant Broadside(const SeaBroadside::Manner& M, int Fired, int Has, double Bearing, double Step)
	{
		SeaBroadside::Lean L;
		L.Step(0.0, M);
		Leant Out;
		int Next = 0;
		const int Frames = static_cast<int>(60.0 / Step);
		for (int K = 1; K <= Frames; ++K)
		{
			const double T = Step * K;
			L.Step(T, M);
			for (; Next < Fired && 1.0 + M.Between * Next <= T; ++Next)
			{
				L.Kick(M, 1.0 / Has, 0.0, Bearing);
			}
			if (std::fabs(L.Off) > std::fabs(Out.Peak))
			{
				Out.Peak = L.Off;
				Out.PeakAt = T - 1.0;
			}
			Out.Fastest = std::max(Out.Fastest, std::fabs(L.Rate));
			if (T > 1.0 + 2.0 * M.Period)
			{
				Out.After2 = std::max(Out.After2, std::fabs(L.Off));
			}
		}
		return Out;
	}

	void Leans()
	{
		std::printf("the lean\n");
		struct Each { const char* Class; const char* What; int Turrets; double Least, Most, Soonest, Latest; };
		for (const Each& E : { Each{ "bb", "a battleship, three triples", 3, 0.9, 1.4, 2.4, 4.0 }, Each{ "ca", "a heavy cruiser, three triples", 3, 0.8, 1.3, 2.0, 3.6 }, Each{ "dd", "a destroyer, five singles", 5, 0.6, 1.1, 1.2, 2.6 } })
		{
			const SeaBroadside::Manner M = SeaBroadside::Of(E.Class);
			const Leant Whole = Broadside(M, E.Turrets, E.Turrets, 90.0, 1.0 / 60.0);
			Check(-Whole.Peak >= E.Least && -Whole.Peak <= E.Most && Whole.PeakAt >= E.Soonest && Whole.PeakAt <= E.Latest,
				std::string(E.What) + ", a whole broadside to starboard: about a degree to port, slowly", Say("%.2f degrees, %.1f s after, %.2f a second at the fastest", Whole.Peak, Whole.PeakAt, Whole.Fastest));
			Check(Whole.After2 < 0.08, "and level again within two of her rolls", Say("%.3f degrees at most after %.0f s", Whole.After2, 2.0 * M.Period));
			const Leant One = Broadside(M, 1, E.Turrets, 90.0, 1.0 / 60.0), Port = Broadside(M, E.Turrets, E.Turrets, 270.0, 1.0 / 60.0), Ahead = Broadside(M, E.Turrets, E.Turrets, 0.0, 1.0 / 60.0);
			Check(std::fabs(One.Peak * E.Turrets - Whole.Peak) < 0.06, "one turret, its share of that", Say("%.2f", One.Peak));
			Check(std::fabs(Port.Peak + Whole.Peak) < 1.0e-9 && std::fabs(Ahead.Peak) < 1.0e-9, "to port the other way, and dead ahead none");
			const Leant Slow = Broadside(M, E.Turrets, E.Turrets, 90.0, 0.1);
			Check(std::fabs(Slow.Peak - Whole.Peak) < 0.03, "the same at ten frames a second as at sixty", Say("%.3f and %.3f", Slow.Peak, Whole.Peak));
			double Worst = 0.0;
			for (double Every = 2.0; Every <= 40.0; Every += 0.5)
			{
				SeaBroadside::Lean L;
				L.Step(0.0, M);
				double Next = 1.0;
				for (double T = 1.0 / 30.0; T < 200.0; T += 1.0 / 30.0)
				{
					L.Step(T, M);
					if (T >= Next)
					{
						L.Kick(M, 1.0, M.Bore * 1.3, 90.0);
						Next += Every;
					}
					Worst = std::max(Worst, std::fabs(L.Off));
				}
			}
			Check(Worst <= 1.65, "salvo upon salvo, however they fall in with her roll", Say("%.2f degrees at most", Worst));
		}
		SeaBroadside::Lean L;
		const SeaBroadside::Manner Bb = SeaBroadside::Of("bb"), Cv = SeaBroadside::Of("cv");
		L.Step(5.0, Bb);
		L.Kick(Bb, 1.0, 406.0, 90.0);
		L.Step(8.0, Bb);
		const double Leaning = L.Off;
		L.Step(30.0, Bb);
		Check(Leaning < -0.5 && L.Off == 0.0 && L.Rate == 0.0, "a skip of more than ten seconds lays her level");
		L.Kick(Cv, 1.0, 127.0, 90.0);
		Check(L.Rate == 0.0, "a carrier's or a merchant's gun moves her not at all");
		SeaBroadside::Lean Ten, Eighteen;
		Ten.Kick(Bb, 1.0, 280.0, 90.0);
		Eighteen.Kick(Bb, 1.0, 460.0, 90.0);
		Check(Ten.Rate / Eighteen.Rate < 0.6 && Eighteen.Rate / -Bb.Rate <= 1.3, "11-inch guns push far less than 18-inch", Say("%.2f and %.2f degrees a second", Ten.Rate, Eighteen.Rate));
	}

	// ---- The guns ----

	void Guns()
	{
		std::printf("the guns\n");
		for (const char* Class : { "bb", "ca", "dd" })
		{
			const SeaBroadside::Manner M = SeaBroadside::Of(Class);
			bool bBack = true, bOut = true;
			double Was = 0.0;
			for (int K = 0; K <= 400; ++K)
			{
				const double S = (M.Back + M.Out) * K / 400.0, Is = SeaBroadside::BackOf(S, M);
				(S < M.Back ? bBack : bOut) = (S < M.Back ? bBack && Is >= Was - 1e-12 : bOut && (Is <= Was + 1e-12 || S < M.Back + 0.01));
				Was = Is;
			}
			Check(bBack && bOut && SeaBroadside::BackOf(-0.01, M) == 0.0 && std::fabs(SeaBroadside::BackOf(M.Back, M) - 1.0) < 1e-9 && SeaBroadside::BackOf(M.Back + M.Out, M) == 0.0,
				std::string(Class) + ": run back, then out, never a jump", Say("%.2f s back, %.2f out", M.Back, M.Out));
			Check(M.Between >= 0.03 && M.Between * 4.0 <= 0.3, std::string(Class) + ": her turrets a few hundredths of a second apart", Say("%.2f s", M.Between));
		}
		const SeaBroadside::Manner Bb = SeaBroadside::Of("bb");
		Check(std::fabs(Bb.Back - 0.43) < 1e-9 && std::fabs(Bb.Out - 0.90) < 1e-9, "a battleship's as the 16-inch's own: 0.43 s back and 0.90 out");
	}

	// ---- The blast, through the game's own kit and recipe ----

	double Flat(void*, double, double) { return 0.0; }

	bool Lay(const std::string& Path, FxLamps::JsonRecipe& Out)
	{
		LandJson::Json Parsed;
		std::string Error;
		if (!LandJson::Parse(ReadAll(Path), Parsed, Error))
		{
			std::printf("%s: %s\n", Path.c_str(), Error.c_str());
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
		V.Right = Vec(-V.Forward.Y, V.Forward.X, 0.0).Unit(Vec(0.0, 1.0, 0.0));
		V.Up = V.Forward.Cross(V.Right);
		if (V.Up.Z < 0.0)
		{
			V.Up = V.Up * -1.0;
		}
		V.PixelsPerRadian = 1700.0;
		V.Sun = Vec(-0.3, 0.7, 0.65).Unit(Vec(0.0, 0.0, 1.0));
		return V;
	}

	void Begin(Battle& Kit, const FxLamps::JsonRecipe& Recipe, bool bFilm)
	{
		Kit.Setup(&Recipe, &Flat, nullptr, 23);
		Kit.SetSrgbBytes(true);
		Kit.UseSea();
		Kit.SetWind(Vec(-3.0, 6.0, 0.0));
		Kit.SetFilm(bFilm, bFilm);
		Kit.SetSeaUp([](double, double) { return 0.0; });
	}

	/** What a frame shows: pieces laid, how much of the picture they cover (pieces' areas, in whole pictures of 1512 by 850),
	 * the brightest of their fire, the highest and the lowest point, how many pieces there are of film. */
	struct Shown
	{
		int Pieces = 0, Filmed = 0, Hot = 0;
		double Cover = 0.0, High = -1.0e9, Low = 1.0e9, Glow = 0.0;
		bool bNumbers = true;
	};
	Shown Look(Battle& Kit, double Now, const Battle::View& Eye)
	{
		Shown Out;
		const int Laid = Kit.Draw(Now, Eye), Each = Kit.PerPuff(), Ring = Kit.Ring();
		const std::vector<Vec>& P = Kit.Points();
		const std::vector<uint8_t>& C = Kit.Colours();
		const std::vector<float>& F = Kit.Films();
		for (int K = 0; K < Laid; ++K)
		{
			const size_t First = static_cast<size_t>(K) * static_cast<size_t>(Each);
			int Most = 0;
			for (size_t I = First; I < First + static_cast<size_t>(Each); ++I)
			{
				Most = std::max(Most, static_cast<int>(C[I * 4 + 3]));
				Out.bNumbers = Out.bNumbers && std::isfinite(P[I].X) && std::isfinite(P[I].Y) && std::isfinite(P[I].Z);
			}
			if (Most == 0)
			{
				continue;
			}
			++Out.Pieces;
			// (its outer ring's polygon on the picture)
			const size_t Rim = First + static_cast<size_t>(Each - Ring);
			double Area = 0.0;
			auto On = [&Eye](const Vec& At, double& X, double& Y) { const Vec D = At - Eye.Eye; const double Z = std::max(D.Dot(Eye.Forward), 1.0); X = Eye.PixelsPerRadian * D.Dot(Eye.Right) / Z; Y = Eye.PixelsPerRadian * D.Dot(Eye.Up) / Z; };
			for (int I = 0; I < Ring; ++I)
			{
				double Ax = 0.0, Ay = 0.0, Bx = 0.0, By = 0.0;
				On(P[Rim + static_cast<size_t>(I)], Ax, Ay);
				On(P[Rim + static_cast<size_t>((I + 1) % Ring)], Bx, By);
				Area += 0.5 * (Ax * By - Bx * Ay);
				Out.High = std::max(Out.High, P[Rim + static_cast<size_t>(I)].Z);
				Out.Low = std::min(Out.Low, P[Rim + static_cast<size_t>(I)].Z);
			}
			Out.Cover += std::fabs(Area) / (1512.0 * 850.0);
			const size_t Tell = static_cast<size_t>(K) * 6;
			if (F.size() >= Tell + 6 && F[Tell] > 1.5f)
			{
				++Out.Filmed;
				Out.Glow = std::max(Out.Glow, static_cast<double>(F[Tell + 5]));
				Out.Hot += F[Tell + 5] > 0.6f ? 1 : 0;
			}
		}
		return Out;
	}

	uint64_t SumOf(const Battle& Kit)
	{
		uint64_t Sum = 1469598103934665603ull;
		auto Fold = [&Sum](const void* From, size_t Bytes)
		{
			const unsigned char* At = static_cast<const unsigned char*>(From);
			for (size_t I = 0; I < Bytes; ++I) { Sum = (Sum ^ At[I]) * 1099511628211ull; }
		};
		for (const Vec& V : Kit.Points()) { const double At[3] = { V.X, V.Y, V.Z }; Fold(At, sizeof(At)); }
		Fold(Kit.Colours().data(), Kit.Colours().size());
		return Sum;
	}

	struct Rig { const char* Row; const char* What; int Turrets; double Long, High, Powder; };
	const std::vector<Rig>& Rigs()
	{
		// ([HIST] Powder: kg a turret burns: three 16-inch charges of 300, three 8-inch of 39, two 5-inch of 7)
		static const std::vector<Rig> All = { { "naval_heavy", "a battleship", 3, 270.0, 12.0, 900.0 }, { "naval_medium", "a heavy cruiser", 3, 190.0, 10.0, 116.0 }, { "naval_light", "a destroyer", 4, 115.0, 7.0, 14.0 } };
		return All;
	}
	/** Her broadside, from turrets along her length, to the east (kit: X north, Y east). */
	void Fire(Battle& Kit, double Now, const Rig& R, const Vec& Middle)
	{
		for (int K = 0; K < R.Turrets; ++K)
		{
			const double Along = R.Long * (0.3 - 0.6 * K / std::max(1, R.Turrets - 1));
			Kit.Muzzle(Now, Middle + Vec(Along, 0.09 * R.Long, R.High), Vec(0.0, 1.0, 0.25).Unit(Vec()), R.Row, "water");
		}
	}

	/** The rows of the guns along the big ships' sides (the owner, 26 December 2026: "make sure all cannons can move around and shoot
	 * in a realistic range of motion"; Battle/ShipSideGuns): one barrel at a time, all along her, for as long as she fights. */
	void SideBlasts(const FxLamps::JsonRecipe& Over)
	{
		struct Side { const char* Row; const char* What; double Powder, Every; int Guns; };
		// ([HIST] Powder: a 5-inch charge of 7 kg, a 155 mm one of 20; Every and Guns: as ShipSideGuns fires and the scene draws them)
		for (const Side& G : { Side{ "naval_side", "a 5-inch gun along her side", 7.0, 4.2, 14 }, Side{ "naval_side_big", "a 6-inch one", 20.0, 8.5, 10 } })
		{
			const double Long = Over.Numbers.at(std::string("muzzle.") + G.Row + ".blast.long_m");
			Check(std::fabs(Long / SeaBroadside::BlastReach(G.Powder) - 1.0) < 0.12, std::string(G.What) + "'s blast by the cube root of its powder", Say("%.0f m, the rule %.0f", Long, SeaBroadside::BlastReach(G.Powder)));
			const Vec Out = Vec(0.0, 1.0, 0.12).Unit(Vec());
			const Battle::View Near = Looking(Vec(60.0, 90.0, 22.0), Vec(0.0, 5.0, 12.0));
			Battle One;
			Begin(One, Over, true);
			Look(One, 0.9, Near);
			One.Muzzle(1.0, Vec(0.0, 0.0, 12.0), Out, G.Row, "water");
			double FireGone = 0.0, Gone = 0.0, Lit = 0.0;
			int Hot = 0, Most = 0;
			for (int K = 1; K <= 60 * 25; ++K)
			{
				const double Since = K / 60.0;
				const Shown Is = Look(One, 1.0 + Since, Near);
				Battle::Lamp Lamps[8];
				for (int I = 0, Many = One.Lamps(1.0 + Since, Lamps, 8, 0.0); I < Many; ++I) { Lit = K < 3 ? std::max(Lit, Lamps[I].Strength) : Lit; }
				Hot = K == 3 ? Is.Hot : Hot;
				FireGone = Is.Hot > 0 ? Since : FireGone;
				Gone = Is.Pieces > 0 ? Since : Gone;
				Most = std::max(Most, Is.Pieces);
			}
			Check(Hot > 0 && FireGone > 0.06 && FireGone < 0.7 && Lit > 0.5, "a round of it: a ball of fire that lights her side, out within the second", Say("%.0f pieces burning at 0.05 s, the last at %.2f s, its lamp %.1f", Hot, FireGone, Lit));
			Check(Gone > 4.0 && Gone < 20.0 && Most <= 40, "its smoke thins away", Say("in %.0f s, %.0f pieces at most", Gone, Most));
			// a side of them, for two minutes, seen from her own rail and from abeam: she is not lost in her own smoke
			for (const bool bFar : { false, true })
			{
				const Battle::View Eye = bFar ? Looking(Vec(40.0, 420.0, 30.0), Vec(0.0, 0.0, 12.0)) : Near;
				Battle All;
				Begin(All, Over, true);
				Look(All, 0.9, Eye);
				double Cover = 0.0;
				int Pieces = 0, Frames = 0, Rounds = 0;
				std::vector<double> Due;
				for (int K = 0; K < G.Guns; ++K) { Due.push_back(1.0 + G.Every * K / G.Guns); }
				for (double T = 1.0; T < 121.0; T += 1.0 / 30.0)
				{
					for (int K = 0; K < G.Guns; ++K)
					{
						if (T < Due[static_cast<size_t>(K)]) { continue; }
						Due[static_cast<size_t>(K)] += G.Every * (0.9 + 0.02 * ((K * 7 + Rounds) % 11));
						All.Muzzle(T, Vec(-55.0 + 110.0 * K / (G.Guns - 1), 0.0, 12.0), Out, G.Row, "water");
						++Rounds;
					}
					const Shown Is = Look(All, T, Eye);
					Pieces = std::max(Pieces, Is.Pieces);
					if (T > 30.0) { Cover += Is.Cover; ++Frames; }
				}
				Check(Pieces < 700 && Cover / Frames < (bFar ? 0.3 : 4.0), bFar ? "all of them, for two minutes, from 400 m abeam" : "and from 100 m", Say("%.0f rounds, %.0f pieces at most, the picture covered %.2f times over", Rounds, Pieces, Cover / Frames));
			}
		}
	}

	void Blasts(const std::string& Project)
	{
		std::printf("the blast\n");
		const std::string Rows = Project + "/Content/Effects/";
		FxLamps::JsonRecipe Plain, Over;
		if (!Lay(Rows + "battle-fx.json", Plain) || !Lay(Rows + "battle-fx.json", Over) || !Lay(Rows + SeaBroadside::RecipeFile, Over))
		{
			Check(false, "the recipe and its overlay read");
			return;
		}
		// (nothing of the overlay but the blasts' own blocks: the kit without the film never reads them)
		FxLamps::JsonRecipe Alone;
		Lay(Rows + SeaBroadside::RecipeFile, Alone);
		bool bOwn = !Alone.Numbers.empty();
		for (const auto& [Path, Number] : Alone.Numbers) { bOwn = bOwn && Path.rfind("muzzle.", 0) == 0 && (Path.find("blast.") != std::string::npos || Path.rfind("muzzle.naval_side", 0) == 0) && Plain.Numbers.count(Path) == 0; }
		Check(bOwn, "the overlay changes no number the recipe already has");
		SideBlasts(Over);

		for (const Rig& R : Rigs())
		{
			const double Long = Over.Numbers[std::string("muzzle.") + R.Row + ".blast.long_m"], Reach = SeaBroadside::BlastReach(R.Powder);
			Check(std::fabs(Long / Reach - 1.0) < 0.12, std::string(R.What) + "'s blast by the cube root of a turret's powder", Say("%.0f m, the rule %.0f", Long, Reach));
			const double Far = 1.42 * R.Long;
			const Battle::View Near = Looking(Vec(0.72 * Far, 0.72 * Far, 6.0 + 0.06 * R.Long), Vec(0.0, 0.1 * R.Long, 0.07 * R.Long));
			Battle Kit, Was;
			Begin(Kit, Over, true);
			Begin(Was, Plain, true);
			Look(Kit, 0.9, Near);
			Look(Was, 0.9, Near);
			Fire(Kit, 1.0, R, Vec());
			Fire(Was, 1.0, R, Vec());
			// (each frame of a sixtieth, as it is played)
			Shown At05, At40, At100, At150, At600;
			double MostCover = 0.0, WasCover = 0.0, SumCover = 0.0, SumWas = 0.0, FireGone = 0.0, Lowest = 0.0, Dips = 0.0;
			int MostPieces = 0, WasPieces = 0;
			bool bNumbers = true;
			for (int K = 1; K <= 60 * 50; ++K)
			{
				const double Since = K / 60.0;
				const Shown Is = Look(Kit, 1.0 + Since, Near), Old = Look(Was, 1.0 + Since, Near);
				bNumbers = bNumbers && Is.bNumbers;
				MostCover = std::max(MostCover, Is.Cover);
				WasCover = std::max(WasCover, Old.Cover);
				SumCover += Is.Cover / 60.0;
				SumWas += Old.Cover / 60.0;
				MostPieces = std::max(MostPieces, Is.Pieces);
				WasPieces = std::max(WasPieces, Old.Pieces);
				FireGone = Is.Hot > 0 ? Since : FireGone;
				Lowest = std::min(Lowest, Is.Pieces > 0 ? Is.Low : 0.0);
				if (K == 3) { At05 = Is; }
				if (K == 24) { At40 = Is; }
				if (K == 60) { At100 = Is; }
				if (K == 90) { At150 = Is; }
				if (K == 360) { At600 = Is; }
				Dips = K > 60 * 45 ? std::max(Dips, static_cast<double>(Is.Pieces)) : Dips;
			}
			Check(bNumbers && At05.Filmed > 0 && At05.Glow > 2.0 && At05.Hot >= At05.Filmed * 3 / 4, "after 0.05 s it is fire", Say("%.0f pieces, %.0f of them burning, glow %.1f", At05.Pieces, At05.Hot, At05.Glow));
			Check(FireGone > 0.1 && FireGone < 1.0 && At100.Hot == 0 && At100.Filmed >= R.Turrets * 4, "gone well within the second, its smoke in its place", Say("the last glow at %.2f s, %.0f pieces at 0.4 s, %.0f at 1", FireGone, At40.Pieces, At100.Pieces));
			Check(At600.Pieces >= R.Turrets * 4 && At600.High > 0.09 * R.Long && Dips == 0.0, "the smoke stands and drifts, and is gone by 45 s", Say("at 6 s %.0f pieces, up to %.0f m", At600.Pieces, At600.High));
			Check(Lowest > -0.35 * Long, "nothing far under the sea (a billow's own picture is clear at its corners)", Say("%.1f m", Lowest));
			std::printf("       what it costs, seen from the broadside's own camera: %d pieces at most (%d with today's rows), the picture covered %.1f times over at most (%.1f), %.0f picture-seconds in all (%.0f)\n",
				MostPieces, WasPieces, MostCover, WasCover, SumCover, SumWas);

			// One turret's old smoke, from across the wind: drawn out down it and thin, not the round ball it stood as until 25 December
			// (each piece weighed by how much it covers; the same without "thins", as it was, beside it).
			struct Cloud { double LongFor = 0.0, Thick = 0.0; };
			const std::string Mine = std::string("muzzle.") + R.Row + ".blast.";
			const auto Shape = [&](bool bThins, double Age)
			{
				FxLamps::JsonRecipe Rows2 = Over;
				if (!bThins) { Rows2.Numbers[Mine + "thins"] = 0.0; }
				const Vec DownWind = Vec(-3.0, 6.0, 0.0).Unit(Vec()), Mid = Vec(0.0, 0.5 * Long, R.High) + Vec(-3.0, 6.0, 0.0) * Age;
				const Battle::View Across = Looking(Mid + Vec(-DownWind.Y, DownWind.X, 0.05) * (12.0 * Long), Mid);
				Battle One;
				Begin(One, Rows2, true);
				Look(One, 0.9, Across);
				One.Muzzle(1.0, Vec(0.0, 0.0, R.High), Vec(0.0, 1.0, 0.25).Unit(Vec()), R.Row, "water");
				for (double T = 1.0; T < 1.0 + Age; T += 0.1) { Look(One, T, Across); }
				const int Laid = One.Draw(1.0 + Age, Across);
				const size_t Each = static_cast<size_t>(One.PerPuff());
				double Weight = 0.0, X = 0.0, Z = 0.0, Xx = 0.0, Zz = 0.0;
				Cloud Out;
				for (size_t I = 0; I < static_cast<size_t>(Laid) * Each; ++I)
				{
					const double W = One.Colours()[I * 4 + 3] / 255.0, Px = (One.Points()[I] - Mid).Dot(DownWind), Pz = One.Points()[I].Z;
					Weight += W;
					X += W * Px;
					Z += W * Pz;
					Xx += W * Px * Px;
					Zz += W * Pz * Pz;
					Out.Thick = std::max(Out.Thick, W);
				}
				Weight = std::max(Weight, 1.0e-9);
				Out.LongFor = std::sqrt(std::max(Xx / Weight - X * X / (Weight * Weight), 0.0) / std::max(Zz / Weight - Z * Z / (Weight * Weight), 1.0e-9));
				return Out;
			};
			// Its fire goes out through deep orange and rust: what glows as it cools, neither white hot nor dark yet, is
			// short of blue, where red light over the pale smoke it turns into read as salmon pink until 26 December
			// (without "soot", as it was, beside it).
			const auto Blue = [&](bool bSoot)
			{
				FxLamps::JsonRecipe Rows3 = Over;
				if (!bSoot) { Rows3.Numbers["muzzle.blast.soot"] = 0.0; }
				Battle One;
				Begin(One, Rows3, true);
				Look(One, 0.9, Near);
				Fire(One, 1.0, R, Vec());
				double Sum = 0.0;
				int Seen = 0;
				for (int K = 1; K <= 60; ++K)
				{
					const int Laid = One.Draw(1.0 + K / 60.0, Near);
					for (size_t I = 0; I < static_cast<size_t>(Laid); ++I)
					{
						const float Glow = One.Films()[I * 6 + 5];
						const uint8_t* Mid = &One.Colours()[I * static_cast<size_t>(One.PerPuff()) * 4];
						if (One.Films()[I * 6] > 1.5f && Glow > 1.0f && Glow < 2.4f && Mid[0] > 0)
						{
							Sum += static_cast<double>(Mid[2]) / Mid[0];
							++Seen;
						}
					}
				}
				return Seen > 0 ? Sum / Seen : -1.0;
			};
			const double Rust = Blue(true), Salmon = Blue(false);
			Check(Rust >= 0.0 && Rust < 0.42 && Rust < 0.85 * Salmon, "and it goes out through deep orange and rust, never salmon pink", Say("%.2f times as blue as red (%.2f as it was)", Rust, Salmon));
			const double Lasts = Over.Numbers[Mine + "smoke_s.0"];
			const Cloud WasOld = Shape(false, 0.6 * Lasts), Old2 = Shape(true, 0.6 * Lasts), WasYoung = Shape(false, 0.22 * Lasts), Young = Shape(true, 0.22 * Lasts);
			Check(Old2.LongFor > 2.0 && Old2.LongFor > 1.4 * WasOld.LongFor && Old2.Thick < 0.8 && Old2.Thick < 0.8 * WasOld.Thick, "its old smoke is drawn out down the wind and thin, no round ball", Say("%.1f times as long as high (%.1f as it was)", Old2.LongFor, WasOld.LongFor) + Say(", at its thickest %.2f (%.2f)", Old2.Thick, WasOld.Thick));
			Check(Young.LongFor > 1.3 && Young.LongFor > 1.2 * WasYoung.LongFor, "and pulled apart from the start: no round clump under her masts seconds after a salvo", Say("after %.1f s %.1f times as long as high (%.1f as it was)", 0.22 * Lasts, Young.LongFor, WasYoung.LongFor));

			// Its light on her own side, her deck and the water by her: a lamp of the kit's, which the engine hangs. As bright as
			// today's row's, and going down with the ball.
			double Lit[3] = { 0.0, 0.0, 0.0 };
			Battle Lamp;
			Begin(Lamp, Over, true);
			Look(Lamp, 0.9, Near);
			Fire(Lamp, 1.0, R, Vec());
			int Next = 0;
			for (int K = 1; K <= 36; ++K)
			{
				Look(Lamp, 1.0 + K / 60.0, Near);
				Battle::Lamp Lamps[8];
				const int Now = Lamp.Lamps(1.0 + K / 60.0, Lamps, 8, 0.0);
				if (K == 1 || K == 9 || K == 36)
				{
					for (int I = 0; I < Now; ++I) { Lit[Next] = std::max(Lit[Next], Lamps[I].Strength); }
					++Next;
				}
			}
			Check(Lit[0] > 1.0 && Lit[1] < Lit[0] && Lit[2] == 0.0, "its flash is a lamp at night, going down, and out by 0.6 s", Say("%.1f, %.1f, %.1f times a 105 mm shell's at 0.02, 0.15 and 0.6 s", Lit[0], Lit[1], Lit[2]));

			// The water: its pieces alone (the ball and its smoke put away), flat and low.
			FxLamps::JsonRecipe Wet = Over;
			const std::string P = std::string("muzzle.") + R.Row + ".blast.";
			Wet.Numbers[P + "alpha"] = 0.0;
			Wet.Numbers[P + "fireball_m"] = 0.0;
			Wet.Numbers[std::string("muzzle.") + R.Row + ".flame_m"] = 0.0;
			const double SeaM = Over.Numbers[P + "sea_m"], HighM = Over.Numbers[P + "sea_high_m"];
			Battle Water;
			Begin(Water, Wet, true);
			const Battle::View Down = Looking(Vec(0.0, SeaM, 400.0), Vec(1.0, SeaM, 0.0));
			Look(Water, 0.9, Down);
			Water.Muzzle(1.0, Vec(0.0, 0.0, R.High), Vec(0.0, 1.0, 0.25).Unit(Vec()), R.Row, "water");
			double Highest = 0.0, Gone = 0.0, Out = 0.0, White = 0.0;
			for (int K = 1; K <= 60 * 8; ++K)
			{
				const Shown Is = Look(Water, 1.0 + K / 60.0, Down);
				Gone = Is.Pieces > 0 ? K / 60.0 : Gone;
				const std::vector<Vec>& Pts = Water.Points();
				const std::vector<uint8_t>& Inks = Water.Colours();
				for (size_t I = 0; I < Pts.size() && I * 4 + 3 < Inks.size(); ++I)
				{
					if (Inks[I * 4 + 3] > 40)
					{
						Highest = std::max(Highest, Pts[I].Z);
						Out = std::max(Out, Pts[I].Y);
						White = std::max(White, static_cast<double>(std::min({ Inks[I * 4], Inks[I * 4 + 1], Inks[I * 4 + 2] })));
					}
				}
			}
			Check(Highest > 0.4 * HighM && Highest < 2.6 * HighM && Gone > 1.0 && Gone < 4.6 && Out > 0.8 * SeaM && Out < 2.6 * SeaM && White > 90.0, "the sea beaten white under her guns: low, and back in seconds",
				Say("%.0f m high, %.0f m out, gone in %.1f s", Highest, Out, Gone));

			// Far off: a third of the pieces, no water; what is under a pixel the kit leaves out, as it does today.
			Battle Off, OffWas;
			Begin(Off, Over, true);
			Begin(OffWas, Plain, true);
			const Battle::View FarEye = Looking(Vec(-9000.0, 0.0, 60.0), Vec(0.0, 0.0, 20.0));
			int FarMost = 0, FarWas = 0;
			for (Battle* One : { &Off, &OffWas })
			{
				Look(*One, 0.9, FarEye);
				Fire(*One, 1.0, R, Vec());
				for (int K = 1; K <= 180; ++K) { int& Most = One == &Off ? FarMost : FarWas; Most = std::max(Most, Look(*One, 1.0 + K / 60.0, FarEye).Pieces); }
			}
			Check(FarMost > 0 && FarMost < FarWas, "9 km off, fewer pieces than today's", Say("%.0f at most, today's rows %.0f", FarMost, FarWas));

			// Without the film, or without the overlay: as it was.
			uint64_t Sums[4] = { 0, 0, 0, 0 };
			for (int Way = 0; Way < 2; ++Way)
			{
				Battle One;
				Begin(One, Way == 0 ? Plain : Over, false);
				for (int K = 0; K < 90; ++K)
				{
					if (K == 5) { Fire(One, K / 30.0, R, Vec()); }
					One.Draw(K / 30.0, Near);
					Sums[Way] = Sums[Way] * 31 + SumOf(One);
				}
			}
			Check(Sums[0] == Sums[1], "without the filmed smoke the overlay changes nothing, to the byte");
		}

		// A line of battle: eight battleships and six cruisers near the eye, each firing all her turrets every so often, in turn
		// and all at one stroke, against the same with today's rows.
		for (const bool bStroke : { false, true })
		{
			int Most[2] = { 0, 0 };
			double Cover[2] = { 0.0, 0.0 }, All[2] = { 0.0, 0.0 };
			int Room = 0;
			for (int Way = 0; Way < 2; ++Way)
			{
				Battle Kit;
				Begin(Kit, Way == 0 ? Plain : Over, true);
				Room = Kit.Room();
				const Battle::View Eye = Looking(Vec(600.0, 1100.0, 60.0), Vec(0.0, 0.0, 20.0));
				Look(Kit, 0.9, Eye);
				for (int K = 1; K <= 30 * 90; ++K)
				{
					const double Now = 1.0 + K / 30.0;
					for (int Ship = 0; Ship < 14; ++Ship)
					{
						const double Due = 2.0 + (bStroke ? 0.0 : Ship * 1.7), Every = Ship < 8 ? 25.0 : 15.0;
						if (Now >= Due && std::floor((Now - Due) / Every) > std::floor((Now - 1.0 / 30.0 - Due) / Every))
						{
							Fire(Kit, Now, Rigs()[Ship < 8 ? 0 : 1], Vec(400.0 * (Ship - 7), -200.0, 0.0));
						}
					}
					const Shown Is = Look(Kit, Now, Eye);
					Most[Way] = std::max(Most[Way], Is.Pieces);
					Cover[Way] = std::max(Cover[Way], Is.Cover);
					All[Way] += Is.Cover / 30.0;
				}
			}
			const std::string How = bStroke ? "a line of eight battleships and six cruisers, all at one stroke" : "a line of eight battleships and six cruisers, in turn";
			Check(Most[1] <= Most[0] && Cover[1] <= 1.1 * Cover[0] && Most[1] < Room / 2, How + ": no more to draw than today", Say("%.0f pieces at most, today %.0f; the picture covered %.1f times over at most, today %.1f", Most[1], Most[0], Cover[1], Cover[0]));
			std::printf("       in all over ninety seconds %.0f picture-seconds, today %.0f\n", All[1], All[0]);
		}
		// (and past the most a second, fewer and bigger ones: sixty turrets in one second)
		{
			Battle Kit;
			Begin(Kit, Over, true);
			const Battle::View Eye = Looking(Vec(600.0, 900.0, 60.0), Vec(0.0, 0.0, 20.0));
			Look(Kit, 0.9, Eye);
			// (looked at in between, as the game does: a flash no picture has shown yet is kept until one has)
			for (int K = 0; K < 20; ++K)
			{
				Fire(Kit, 1.0 + 0.05 * K, Rigs()[0], Vec(60.0 * (K - 10), -200.0, 0.0));
				Look(Kit, 1.0 + 0.05 * K, Eye);
				Look(Kit, 1.025 + 0.05 * K, Eye);
			}
			const int Is = Look(Kit, 2.2, Eye).Pieces;
			const double MostS = Over.Numbers["muzzle.blast.most_a_second"];
			Check(Is > 60 * 3 && Is <= static_cast<int>(2.0 * MostS + 60.0 * 4.0), "sixty turrets in a second: each its few, the rest held to the most a second", Say("%.0f pieces", Is));
		}
	}

	// ---- The camera ----

	struct Found
	{
		double T = -1.0;
		int Subject = -1;
		SeaBroadside::Shot Shot;
		SeaBroadside::Spot Drift;
		std::vector<SeaBroadside::Other> Others;
		std::string Class;
	};
	double Across(const SeaBroadside::Eye& E, double X, double Y) // (degrees off the picture's middle)
	{
		return std::remainder((std::atan2(X - E.At.X, Y - E.At.Y) - std::atan2(E.Look.X - E.At.X, E.Look.Y - E.At.Y)) * 180.0 / SeaBroadside::Pi_, 360.0);
	}

	/** Whether the eye is where it should be, Where told in short. */
	bool Good(const SeaBroadside::Shot& S, int End, const std::vector<SeaBroadside::Other>& Others, std::string& Why)
	{
		using namespace SeaBroadside;
		const Eye E = EyeOf(S, End);
		double Side = 1.0;
		const double Fire = BearingOf(S, Side);
		const double H = Rad(S.Heading), Ax = std::sin(H), Ay = std::cos(H), Sx = std::cos(H) * Side, Sy = -std::sin(H) * Side;
		const double Dx = E.At.X - S.At.X, Dy = E.At.Y - S.At.Y, Out = Dx * Sx + Dy * Sy, Along = Dx * Ax + Dy * Ay, Away = std::hypot(Dx, Dy);
		const double Seen = std::atan2(Out, Along) * 180.0 / Pi_;
		bool bIn = true;
		for (const double End2 : { 0.5, -0.5 })
		{
			bIn = bIn && std::fabs(Across(E, S.At.X + Ax * S.Long * End2, S.At.Y + Ay * S.Long * End2)) < 0.5 * E.Lens;
		}
		const double F = Rad(S.Heading + Side * Fire);
		double Nearest = 1.0e9;
		for (const double From : { 0.3, -0.3 })
		{
			const double Bx = S.At.X + Ax * S.Long * From + std::sin(F) * 0.38 * S.Long, By = S.At.Y + Ay * S.Long * From + std::cos(F) * 0.38 * S.Long;
			bIn = bIn && std::fabs(Across(E, Bx, By)) < 0.5 * E.Lens;
			Nearest = std::min(Nearest, std::hypot(Bx - E.At.X, By - E.At.Y));
		}
		double Ship = 1.0e9;
		for (const Other& O : Others)
		{
			Ship = std::min(Ship, std::hypot(O.At.X - E.At.X, O.At.Y - E.At.Y) - 0.5 * O.Long);
		}
		char Text[256];
		std::snprintf(Text, sizeof(Text), "fires at %.0f, eye at %.0f off her %s bow, %.0f m off, %.0f up, lens %.0f, %.0f m from the blast", Fire, Seen, Side > 0 ? "starboard" : "port", Away, E.Up, E.Lens, Nearest);
		Why = Text;
		return Out > 0.5 * S.Long && E.Up < 26.0 && E.Up > 8.0 && std::fabs(Seen - Fire) >= ClearOfFire - 1e-6 && bIn && Nearest > 0.4 * S.Long && Ship > 25.0;
	}

	void Cameras(const std::vector<std::string>& Recordings)
	{
		std::printf("the camera\n");
		// Every bearing she can fire on, both ends the core would give.
		bool bAll = true;
		std::string Worst, Why;
		for (double Heading = 0.0; Heading < 360.0; Heading += 45.0)
		{
			for (double Bearing = -179.0; Bearing <= 180.0; Bearing += 1.0)
			{
				for (const double Long : { 115.0, 190.0, 263.0 })
				{
					SeaBroadside::Shot S;
					S.At = { 5000.0, 7000.0 };
					S.Heading = Heading;
					S.Long = Long;
					S.Target = { 5000.0 + 12000.0 * std::sin(SeaBroadside::Rad(Heading + Bearing)), 7000.0 + 12000.0 * std::cos(SeaBroadside::Rad(Heading + Bearing)) };
					for (const double Drift : { 12.0, -12.0 })
					{
						const int End = SeaBroadside::EndOf(S, { Drift * std::sin(SeaBroadside::Rad(Heading)), Drift * std::cos(SeaBroadside::Rad(Heading)) }, {});
						if (!Good(S, End, {}, Why))
						{
							bAll = false;
							Worst = Why;
						}
					}
				}
			}
		}
		Check(bAll, "on whatever bearing she fires: on that side, low, clear of the fire, ship and blast in the picture", Worst);
		// One right ahead, as she weaves five degrees either way: the camera stays on the side it took.
		{
			SeaBroadside::Shot S;
			S.Long = 263.0;
			S.Target = { 0.0, 12000.0 };
			S.Heading = 5.0;
			SeaBroadside::BearingOf(S, S.Side);
			const SeaBroadside::Eye First = SeaBroadside::EyeOf(S, -1);
			double Most = 0.0;
			SeaBroadside::Eye Was = First;
			for (double T = 0.0; T < 60.0; T += 0.1)
			{
				S.Heading = 5.0 * std::cos(T * 0.2);
				const SeaBroadside::Eye E = SeaBroadside::EyeOf(S, -1);
				Most = std::max(Most, std::hypot(E.At.X - Was.At.X, E.At.Y - Was.At.Y));
				Was = E;
			}
			Check(Most < 1.0, "one right ahead of a ship that weaves: the camera keeps its side", Say("%.2f m a tenth of a second at most", Most));
		}
		int With = 0;
		for (const std::string& Path : Recordings)
		{
			const std::string Name = Path.substr(Path.find_last_of('/') + 1);
			SeaFeed::Recording Rec;
			std::string Error;
			if (!SeaFeed::ReadRecording(ReadAll(Path), Rec, Error) || Rec.Views.empty())
			{
				Check(false, Name + " read", Error);
				continue;
			}
			// (as ASeaBattle::PlanShots plays its trial: a battleship's first salvo, else the first of any)
			SeaShow::Show Trial(Rec.Seed ? Rec.Seed : 239);
			Trial.SetField(Rec.Board);
			Trial.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
			const double Mid = Rec.Board.Size * 0.5;
			Trial.Eye = SeaShow::Vec(Mid, Mid - 3000.0, 900.0);
			size_t Given = 0;
			auto TakeNext = [&]() { const SeaFeed::Frame& F = Rec.Views[Given++]; Trial.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact); };
			TakeNext();
			Found Is;
			bool bBig = false;
			int Kept = 0, Aim = -1;
			std::string KeptBad;
			const double EndT = Rec.Views.back().Head.T;
			int KeptEnd = 1;
			for (double T = Rec.Views.front().Head.T; T <= EndT + 1e-6; T += 0.25)
			{
				while (Given < Rec.Views.size() && Rec.Views[Given - 1].Head.T <= T + 1e-9) { TakeNext(); }
				Trial.Advance(T);
				for (const SeaShow::Fx& E : Trial.Effects)
				{
					if (E.Kind != SeaShow::FxKind::Salvo || !(Is.T < 0.0 || (!bBig && E.What == "bb"))) { continue; }
					const SeaShow::ShipOut* From = Trial.Ship(E.Key);
					if (!From) { continue; }
					bBig = E.What == "bb";
					Is = Found();
					Is.T = T;
					Is.Subject = E.Key;
					Is.Class = E.What;
					Is.Shot.At = { From->At.X, From->At.Y };
					Is.Shot.Heading = From->Heading;
					Is.Shot.Long = From->Long;
					Aim = From->Aim;
					const SeaShow::ShipOut* On = Trial.Ship(Aim);
					Is.Shot.Target = On ? SeaBroadside::Spot{ On->At.X, On->At.Y } : SeaBroadside::Spot{ E.Aim.X, E.Aim.Y };
					const double H = SeaBroadside::Rad(From->Heading);
					Is.Drift = { Trial.Wind().X - From->Speed * std::sin(H), Trial.Wind().Y - From->Speed * std::cos(H) };
					for (const SeaShow::ShipOut& Ship : Trial.Ships())
					{
						if (Ship.Key != E.Key && Ship.bShown) { Is.Others.push_back({ { Ship.At.X, Ship.At.Y }, Ship.Long }); }
					}
					KeptEnd = SeaBroadside::EndOf(Is.Shot, Is.Drift, Is.Others);
					SeaBroadside::BearingOf(Is.Shot, Is.Shot.Side); // (the side taken, kept as the shot is held)
					Kept = 0;
					KeptBad.clear();
				}
				Trial.Effects.clear();
				// (and held while it is watched: she steams on, the eye with her)
				if (Is.T >= 0.0 && T > Is.T && T <= Is.T + 10.0)
				{
					const SeaShow::ShipOut* Now = Trial.Ship(Is.Subject);
					const SeaShow::ShipOut* On = Trial.Ship(Aim);
					if (Now && On && Now->bShown)
					{
						SeaBroadside::Shot S = Is.Shot;
						S.At = { Now->At.X, Now->At.Y };
						S.Heading = Now->Heading;
						S.Target = { On->At.X, On->At.Y };
						std::vector<SeaBroadside::Other> Near;
						for (const SeaShow::ShipOut& Ship : Trial.Ships())
						{
							if (Ship.Key != Is.Subject && Ship.bShown) { Near.push_back({ { Ship.At.X, Ship.At.Y }, Ship.Long }); }
						}
						std::string Told;
						++Kept;
						if (!Good(S, KeptEnd, Near, Told) && KeptBad.empty()) { KeptBad = Say("%.1f s on: ", T - Is.T) + Told; }
					}
				}
			}
			if (Is.T < 0.0)
			{
				std::printf("       %s: no gun is fired\n", Name.c_str());
				continue;
			}
			if (Is.Class == "ss" || Is.Class == "mv")
			{
				std::printf("       %s: its first gun is a boat's or a merchant's\n", Name.c_str());
			}
			++With;
			const bool bGood = Good(Is.Shot, KeptEnd, Is.Others, Why);
			Check(bGood, Name + Say(", %.1f s, ", Is.T) + Is.Class + (KeptEnd > 0 ? ", off her bow" : ", off her quarter"), Why);
			Check(KeptBad.empty(), "  and for the ten seconds after", KeptBad.empty() ? Say("%.0f looks", Kept) : KeptBad);
		}
		Check(With > 0 || Recordings.empty(), "recordings with a broadside", Say("%.0f of %.0f", With, static_cast<double>(Recordings.size())));
	}

	// ---- Anti-aircraft bursts over the fleet (battle-fx-sea-flak.json) ----

	/** One frame's bursts from across the wind: Pieces, how many of them film, the thickest of them, the mean of their colour
	 * (0 black to 1 white), and how much longer than high the smoke stands. */
	struct Puffs { int Pieces = 0, Filmed = 0; double Thick = 0.0, Pale = 0.0, LongFor = 0.0; };
	Puffs PuffsOf(Battle& Kit, double Now, const Battle::View& Eye, const Vec& DownWind)
	{
		Puffs Out;
		const size_t Laid = static_cast<size_t>(Kit.Draw(Now, Eye)), Each = static_cast<size_t>(Kit.PerPuff());
		double Weight = 1.0e-9, X = 0.0, Z = 0.0, Xx = 0.0, Zz = 0.0;
		for (size_t K = 0; K < Laid; ++K)
		{
			double Most = 0.0;
			for (size_t I = K * Each; I < (K + 1) * Each; ++I)
			{
				const uint8_t* C = &Kit.Colours()[I * 4];
				const double W = C[3] / 255.0, Px = Kit.Points()[I].Dot(DownWind), Pz = Kit.Points()[I].Z;
				Most = std::max(Most, W);
				Weight += W;
				X += W * Px;
				Z += W * Pz;
				Xx += W * Px * Px;
				Zz += W * Pz * Pz;
				Out.Pale += W * (C[0] + C[1] + C[2]) / 765.0;
			}
			Out.Pieces += Most > 0.0 ? 1 : 0;
			Out.Filmed += Most > 0.0 && Kit.Films().size() >= (K + 1) * Battle::FilmTold && Kit.Films()[K * Battle::FilmTold] > 1.5f ? 1 : 0;
			Out.Thick = std::max(Out.Thick, Most);
		}
		Out.Pale /= Weight;
		Out.LongFor = std::sqrt(std::max(Xx / Weight - X * X / (Weight * Weight), 0.0) / std::max(Zz / Weight - Z * Z / (Weight * Weight), 1.0e-9));
		return Out;
	}

	void Bursts(const std::string& Project, const std::vector<std::string>& Recordings)
	{
		std::printf("anti-aircraft bursts\n");
		const std::string Rows = Project + "/Content/Effects/";
		FxLamps::JsonRecipe Painted, Filmed, Alone;
		if (!Lay(Rows + "battle-fx.json", Painted) || !Lay(Rows + "battle-fx.json", Filmed) || !Lay(Rows + "battle-fx-sea-flak.json", Filmed) || !Lay(Rows + "battle-fx-sea-flak.json", Alone))
		{
			Check(false, "their recipe read");
			return;
		}
		bool bOwn = !Alone.Numbers.empty();
		for (const auto& [Path, Number] : Alone.Numbers) { bOwn = bOwn && Path.rfind("air_flak.heavy.filmed.", 0) == 0; }
		Check(bOwn, "the overlay changes no number the recipe already has");
		const Vec DownWind = Vec(-3.0, 6.0, 0.0).Unit(Vec());
		auto Fly = [&](int Number, const std::vector<double>& Ages)
		{
			const Vec At(170.0 * Number, 90.0 * Number, 420.0);
			Battle Kit;
			Begin(Kit, Filmed, true);
			const Battle::View Eye = Looking(At + Vec(-DownWind.Y, DownWind.X, 0.0) * 900.0, At);
			Kit.Draw(0.9, Eye);
			Kit.AirFlak(1.0, At, "heavy");
			std::vector<Puffs> Out;
			for (const double Age : Ages) { Out.push_back(PuffsOf(Kit, 1.0 + Age, Eye, DownWind)); }
			return Out;
		};
		constexpr int Many = 40;
		double Pale[2] = { 0.0, 0.0 }, LongFor[2] = { 0.0, 0.0 };
		int Most = 0, NotFilmed = 0, Left = 0, Alive[2] = { 0, 0 };
		for (int K = 0; K < Many; ++K)
		{
			const std::vector<Puffs> Is = Fly(K, { 0.6, 14.0, 24.0, 32.0, 45.0 });
			Most = std::max(Most, Is[0].Pieces);
			NotFilmed += Is[0].Pieces - Is[0].Filmed;
			for (size_t I = 0; I < 2; ++I) { Pale[I] += Is[I].Pale / Many; LongFor[I] += Is[I].LongFor / Many; }
			Alive[0] += Is[2].Pieces > 0 ? 1 : 0;
			Alive[1] += Is[3].Pieces > 0 ? 1 : 0;
			Left += Is[4].Pieces;
		}
		Check(NotFilmed == 0 && Most <= 11, "all of it billows, eleven at most", Say("%.0f painted, %.0f at most", NotFilmed, Most));
		Check(Pale[0] < 0.25 && Pale[1] > 1.4 * Pale[0], "black as it bursts, grey after", Say("%.2f of white after half a second, %.2f after 14", Pale[0], Pale[1]));
		Check(LongFor[1] > 1.3 * LongFor[0] && LongFor[1] > 1.4, "and pulled apart down the wind, no round dot", Say("%.2f times as long as high, %.2f after 14 s", LongFor[0], LongFor[1]));
		Check(Alive[0] > Many / 2 && Alive[1] < Alive[0] && Alive[1] > 0 && Left == 0, "not all gone at once, and none left after 45 s", Say("of %.0f, %.0f stand after 24 s, %.0f after 32", Many, Alive[0], Alive[1]));
		{
			Battle Was, Is;
			Begin(Was, Painted, false);
			Begin(Is, Filmed, false);
			const Battle::View Eye = Looking(Vec(900.0, 0.0, 300.0), Vec(0.0, 0.0, 420.0));
			bool bSame = true;
			for (Battle* Kit : { &Was, &Is }) { Kit->Draw(0.9, Eye); Kit->AirFlak(1.0, Vec(0.0, 0.0, 420.0), "heavy"); }
			for (const double T : { 1.05, 2.0, 6.0, 12.0 }) { Was.Draw(T, Eye); Is.Draw(T, Eye); bSame = bSame && SumOf(Was) == SumOf(Is); }
			Check(bSame, "without the film's sheet every puff to the byte as before");
		}
		for (const std::string& Path : Recordings)
		{
			SeaFeed::Recording Rec;
			std::string Error;
			if (!SeaFeed::ReadRecording(ReadAll(Path), Rec, Error) || Rec.Views.empty())
			{
				continue; // (said by the cameras)
			}
			SeaShow::Show Show(Rec.Seed ? Rec.Seed : 239);
			Show.SetField(Rec.Board);
			Show.SetMine(SeaFeed::SideOf(Rec.Views.front().Head.Me));
			const double Mid = Rec.Board.Size * 0.5;
			Show.Eye = SeaShow::Vec(Mid, Mid - 3000.0, 900.0);
			Battle Kits[2];
			Begin(Kits[0], Painted, true);
			Begin(Kits[1], Filmed, true);
			size_t Given = 0;
			int Fell = 0, High[2] = { 0, 0 };
			for (double T = Rec.Views.front().Head.T, Ends = Rec.Views.back().Head.T; T <= Ends + 1e-6; T += 0.5)
			{
				for (; Given < Rec.Views.size() && (Given == 0 || Rec.Views[Given - 1].Head.T <= T + 1e-9); ++Given) { const SeaFeed::Frame& F = Rec.Views[Given]; Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact); }
				Show.Advance(T);
				Vec Seen;
				bool bAny = false;
				for (const SeaShow::Fx& E : Show.Effects)
				{
					if (E.Kind != SeaShow::FxKind::Flak) { continue; }
					Seen = Vec(E.At.X, E.At.Y, E.At.Z);
					bAny = true;
					++Fell;
					for (Battle& Kit : Kits) { Kit.AirFlak(T, Seen, E.What.c_str()); }
				}
				Show.Effects.clear();
				if (!bAny) { continue; }
				const Battle::View Eye = Looking(Seen + Vec(2500.0, -4000.0, 500.0), Seen);
				for (int K = 0; K < 2; ++K) { High[K] = std::max(High[K], Kits[K].Draw(T, Eye)); }
			}
			if (Fell > 0)
			{
				Check(High[1] <= 1200, Path.substr(Path.find_last_of('/') + 1) + ": its bursts leave the kit's 3,000 pieces room", Say("%.0f bursts, %.0f pieces at most, %.0f as they were painted", Fell, High[1], High[0]));
			}
		}
	}

	// ---- The scene ----

	void Scene(const std::string& Project)
	{
		std::printf("the scene\n");
		const std::string Cpp = ReadAll(Project + "/Source/TheaterCommand/Battle/SeaBattle.cpp"), Ship = ReadAll(Project + "/Source/TheaterCommand/Release2Ship.cpp");
		auto Has = [](const std::string& Text, const char* What) { return Text.find(What) != std::string::npos; };
		struct Pin { const char* What; const char* Line; };
		for (const Pin& P : {
				Pin{ "the switch, only with the fires' film", "bBroadside = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaBroadside=\", bFilmedFires, &bRefused);" },
				Pin{ "its rows laid over under it", "if (bBroadside)\n\t{\n\t\tEffects->LayOver(UTF8_TO_TCHAR(SeaBroadside::RecipeFile));" },
				Pin{ "off again where the film's sheet is missing", "bBroadside = bBroadside && bFilmedFires && Effects;" },
				Pin{ "her lean, added to her heel under it", "Ship.Heel + (Under ? Under->Shudder(Ship.Key, S.BattleT) : 0.0) + (bBroadside ? LeanOf(Ship) : 0.0)" },
				Pin{ "her turrets' ripple by it, else as before", "bBroadside ? SeaBroadside::Of(Ship.Class).Between : ShipTurrets::RippleOf(bBattleship, bDestroyer)" },
				Pin{ "their run back by it, else as before", ": ShipTurrets::BackOf(Is, S.BattleT, ShipTurrets::RunOutOf(bBattleship, bDestroyer))" },
				Pin{ "the side guns' flash by its rows, else as a heavy anti-aircraft gun's", "!bBroadside ? TEXT(\"ship_aa\") : Shot.Mm >= 140.0 ? TEXT(\"naval_side_big\") : TEXT(\"naval_side\")" },
				Pin{ "the bursts' rows laid over, unless the old ones are asked for", "TEXT(\"TheaterSeaOldFlakPuffs\")))\n\t{\n\t\tEffects->LayOver(TEXT(\"battle-fx-sea-flak.json\"));" },
				Pin{ "the eye of the broadside from the core", "SeaBroadside::EyeOf(" }, Pin{ "its end chosen as the shot is planned", "SeaBroadside::EndOf(" } })
		{
			Check(Has(Cpp, P.Line), P.What, "SeaBattle.cpp");
		}
		const size_t Row = Ship.find("TEXT(\"seabroadside\")");
		const std::string Line = Row == std::string::npos ? std::string() : Ship.substr(Row, Ship.find("\n", Row) - Row);
		Check(Has(Line, "TEXT(\"-TheaterSeaBroadside=1\"), true,") && Has(Line, "only if it looks right and sea battles stay smooth on the Mac, else off"), "its row on OPTIONS, on by the owner's choice", "Release2Ship.cpp");
	}
}

int main(int Count, char** Args)
{
	if (Count < 2)
	{
		std::printf("broadside_test <the project's folder> [recording.json ...]\n");
		return 2;
	}
	const std::string Project = Args[1];
	Leans();
	Guns();
	Blasts(Project);
	const std::vector<std::string> Recordings(Args + 2, Args + Count);
	Bursts(Project, Recordings);
	Cameras(Recordings);
	Scene(Project);
	std::printf(Failed ? "sea_broadside: %d FAILED\n" : "sea_broadside: all passed\n", Failed);
	return Failed ? 1 : 0;
}
