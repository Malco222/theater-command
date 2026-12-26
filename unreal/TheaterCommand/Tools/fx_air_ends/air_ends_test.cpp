// The ends of the air battle's smoke trails, and its bombs' bursts far below, measured on the picture the effects kit
// lays (Effects/TheaterFxCore, no engine). Brian's Mac, 24 December; AIR-SCENE.md items 140 and 141. Run by run.sh.
//
// A trail is drawn by a small rasterizer against a pale sky, and read as a line: at each column of the picture, how much
// of the sky's light the smoke takes away over the column's whole height. A slab's square end, a change of kind cut
// straight across, and pieces that stand in twice over all show as a step from one column to the next.
//
//   1. Ends: a burning engine put out (fire, the extinguisher's white puff, a thin streak), from 2.5 km and 500 m; smoke
//      that catches fire; a trail stopped: no step at any moment, no gap behind the aircraft, and the end frays. The last
//      is also drawn with the recipe's key out (game.trail_fray), where it does end in a step: the measure sees it. (The
//      kit before these mends fails 10 of the 12 checks of parts 1 to 3.)
//   2. What must not fray: a trail handed from one kit to another, and one stopped and started again.
//      And smoke that passes from one kit to the other joined, TrailTake (item 203): no gap and no step where it passed,
//      at any speed, and nothing left standing in the kit it left.
//   3. No strip folds over itself (the dark ruled lines).
//   4. The bombs: no two alike, their colour by their ground, and with the keys out one like the next.

#define private public // (the test reads the kit's pieces, as tools/battle-fx/preview/barrage.cpp does)
#include "../fx_lamps/fx_lamps_recipe.h"
#undef private

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using FxLamps::JsonRecipe;
	using TheaterFx::Battle;
	using TheaterFx::Bit;
	using TheaterFx::Vec;

	int Checks = 0, Failed = 0;

	void Check(bool bOk, const char* What, const std::string& Got)
	{
		++Checks;
		if (!bOk)
		{
			++Failed;
		}
		std::printf("  %s %-88s %s\n", bOk ? "ok  " : "FAIL", What, Got.c_str());
	}

	std::string Fmt(const char* F, double A = 0.0, double B = 0.0, double C = 0.0)
	{
		char Buf[256];
		std::snprintf(Buf, sizeof(Buf), F, A, B, C);
		return Buf;
	}

	constexpr int Wide = 900, High = 90;
	constexpr double Speed = 75.0; // (a bomber's, metres a second)
	const std::array<double, 3> Sky = { 0.40, 0.42, 0.45 };

	/** The eye abeam of the aircraft, Off metres away, its picture's middle Behind metres behind it. */
	Battle::View Abeam(const Vec& Plane, double Off, double Behind, double LensDeg)
	{
		Battle::View V;
		V.Eye = Plane + Vec(-Behind, -Off, 0.0);
		V.Forward = Vec(0.0, 1.0, 0.0);
		V.Right = Vec(1.0, 0.0, 0.0);
		V.Up = Vec(0.0, 0.0, 1.0);
		V.HalfAcross = std::tan(0.5 * LensDeg * 3.14159265358979323846 / 180.0);
		V.HalfUp = V.HalfAcross * High / Wide;
		V.PixelsPerRadian = 0.5 * Wide / V.HalfAcross;
		V.Sun = Vec(0.4, -0.5, 0.5).Unit();
		return V;
	}

	double Cross(const std::array<double, 2>& A, const std::array<double, 2>& B, const std::array<double, 2>& C)
	{
		return (B[0] - A[0]) * (C[1] - A[1]) - (C[0] - A[0]) * (B[1] - A[1]);
	}

	/** The picture's columns: the light the smoke takes from the sky down each, in whole pixels of black. And the folds:
	 * of every fan and ring laid, the area wound the other way round from the rest of it, in pixels. */
	struct Seen
	{
		std::vector<double> Took;
		double Folded = 0.0;
	};

	/** What one or two kits drew this moment, the second's over the first's: each kit and how many pieces it laid. */
	Seen Look(const std::vector<std::pair<const Battle*, int>>& Kits, const Battle::View& V)
	{
		const Battle& Fx = *Kits.front().first;
		std::vector<float> P(static_cast<size_t>(Wide * High) * 3);
		for (size_t I = 0; I < P.size(); ++I)
		{
			P[I] = static_cast<float>(Sky[I % 3]);
		}
		Seen Out;
		const size_t Per = static_cast<size_t>(Fx.PerPuff()), Ring = static_cast<size_t>(Fx.Ring());
		const double Gain = Fx.PictureGain();
		std::vector<std::array<double, 2>> S(Per);
		std::vector<std::array<double, 4>> Q(Per);
		auto Tri = [&P, &S, &Q](size_t A, size_t B, size_t C)
		{
			const double Area = Cross(S[A], S[B], S[C]);
			if (std::fabs(Area) < 1e-9)
			{
				return Area;
			}
			const int X0 = static_cast<int>(std::max(0.0, std::floor(std::min({ S[A][0], S[B][0], S[C][0] })))), X1 = static_cast<int>(std::min(Wide - 1.0, std::ceil(std::max({ S[A][0], S[B][0], S[C][0] }))));
			const int Y0 = static_cast<int>(std::max(0.0, std::floor(std::min({ S[A][1], S[B][1], S[C][1] })))), Y1 = static_cast<int>(std::min(High - 1.0, std::ceil(std::max({ S[A][1], S[B][1], S[C][1] }))));
			for (int Y = Y0; Y <= Y1; ++Y)
			{
				for (int X = X0; X <= X1; ++X)
				{
					const std::array<double, 2> At = { X + 0.5, Y + 0.5 };
					const double Wa = Cross(At, S[B], S[C]) / Area, Wb = Cross(At, S[C], S[A]) / Area, Wc = 1.0 - Wa - Wb;
					if (Wa < 0.0 || Wb < 0.0 || Wc < 0.0)
					{
						continue;
					}
					float* Px = &P[static_cast<size_t>(Y * Wide + X) * 3];
					const double Alpha = Wa * Q[A][3] + Wb * Q[B][3] + Wc * Q[C][3];
					for (size_t K = 0; K < 3; ++K)
					{
						const double Is = Wa * Q[A][K] + Wb * Q[B][K] + Wc * Q[C][K];
						Px[K] = static_cast<float>(Is * Alpha + static_cast<double>(Px[K]) * (1.0 - Alpha));
					}
				}
			}
			return Area;
		};
		std::vector<std::pair<const Battle*, size_t>> Pieces;
		for (const auto& Kit : Kits)
		{
			for (size_t E = 0; E < static_cast<size_t>(Kit.second); ++E)
			{
				Pieces.emplace_back(Kit.first, E);
			}
		}
		for (const auto& [Of, E] : Pieces)
		{
			bool bAhead = true;
			for (size_t K = 0; K < Per; ++K)
			{
				const Vec D = Of->Points()[E * Per + K] - V.Eye;
				const double Deep = D.Dot(V.Forward);
				if (!(Deep > 1.0))
				{
					bAhead = false;
					break;
				}
				S[K] = { 0.5 * Wide + V.PixelsPerRadian * D.Dot(V.Right) / Deep, 0.5 * High - V.PixelsPerRadian * D.Dot(V.Up) / Deep };
				for (size_t C = 0; C < 4; ++C)
				{
					Q[K][C] = Of->Colours()[(E * Per + K) * 4 + C] / 255.0 * (C < 3 ? Gain : 1.0);
				}
			}
			if (!bAhead)
			{
				continue;
			}
			double Over = 0.0, Under = 0.0;
			for (size_t K = 0; K < Ring; ++K)
			{
				const size_t Next = (K + 1) % Ring;
				const double A = Tri(0, 1 + K, 1 + Next);
				(A > 0.0 ? Over : Under) += std::fabs(A);
				Tri(1 + K, 1 + Next, 1 + Ring + Next);
				Tri(1 + K, 1 + Ring + Next, 1 + Ring + K);
			}
			Out.Folded = std::max(Out.Folded, 0.5 * std::min(Over, Under));
		}
		Out.Took.assign(static_cast<size_t>(Wide), 0.0);
		for (int X = 0; X < Wide; ++X)
		{
			for (int Y = 0; Y < High; ++Y)
			{
				Out.Took[static_cast<size_t>(X)] += 1.0 - static_cast<double>(P[static_cast<size_t>(Y * Wide + X) * 3 + 1]) / Sky[1];
			}
		}
		return Out;
	}

	/** The greatest step in the smoke from one column to the next but one, against the smoke there: how much more one side
	 * takes than the other, in pixels of black. A soft wisp's edge is well under a pixel; a slab's is most of its height. */
	double Step(const Seen& S, int From, int To, int* Where = nullptr)
	{
		double Most = 0.0;
		for (int X = std::max(From, 2); X < std::min(To, Wide - 3); ++X)
		{
			// (across the step and no further: less how much the smoke changes on either side of it, so a slope is none)
			const size_t I = static_cast<size_t>(X);
			const double Here = std::fabs(S.Took[I + 1] - S.Took[I - 1]);
			const double Beside = std::max(std::fabs(S.Took[I - 1] - S.Took[I - 2]), std::fabs(S.Took[I + 2] - S.Took[I + 1]));
			if (Here - 2.0 * Beside > Most)
			{
				Most = Here - 2.0 * Beside;
				if (Where != nullptr)
				{
					*Where = X;
				}
			}
		}
		return Most;
	}

	struct Change
	{
		double At;
		const char* Kind; // ("stop", "hand over", or a trail's kind)
	};

	/** Plays one aircraft's trail and gives what the eye sees of it at each of Looks. */
	std::vector<Seen> Play(const JsonRecipe& R, const std::vector<Change>& Plan, const std::vector<double>& Looks, double Off, double Behind, double LensDeg)
	{
		Battle Fx;
		Fx.Setup(&R, +[](void*, double, double) { return -6000.0; }, nullptr, 7);
		Fx.SetWind(Vec());
		Fx.SetDrawBeyond(1.0e6);
		Fx.SetSky(0.75f, 0.78f, 0.82f);
		std::vector<Seen> Out;
		size_t Next = 0;
		for (int F = 0; Out.size() < Looks.size(); ++F)
		{
			const double T = F / 30.0;
			const Vec At(Speed * T, 0.0, 0.0), Vel(Speed, 0.0, 0.0);
			for (; Next < Plan.size() && Plan[Next].At <= T; ++Next)
			{
				const std::string Kind = Plan[Next].Kind;
				if (Kind == "stop" || Kind == "hand over")
				{
					Fx.TrailStop(1, Kind != "stop");
				}
				else
				{
					Fx.TrailStart(T, 1, At, Vel, Plan[Next].Kind, 31.6);
				}
			}
			Fx.TrailMove(T, 1, At, Vel);
			const Battle::View V = Abeam(At, Off, Behind, LensDeg);
			const int N = Fx.Draw(T, V);
			if (T + 1e-6 >= Looks[Out.size()])
			{
				Out.push_back(Look({ { &Fx, N } }, V));
			}
		}
		return Out;
	}

	double MostStep(const std::vector<Seen>& All, int From, int To)
	{
		double Most = 0.0;
		for (const Seen& S : All)
		{
			Most = std::max(Most, Step(S, From, To));
		}
		return Most;
	}

	/** The recipe with a trail's end as it was cut. */
	JsonRecipe Cut(const JsonRecipe& R)
	{
		JsonRecipe Out = R;
		Out.Numbers["game.trail_fray.over_s.0"] = 0.0;
		Out.Numbers["game.trail_fray.over_s.1"] = 0.0;
		return Out;
	}

	void Ends(const JsonRecipe& R)
	{
		std::printf("a trail's end, 2.5 km and 500 m off\n");
		struct View_
		{
			const char* Name;
			double Off, Behind, Lens;
		};
		const View_ Views[] = { { "2.5 km", 2500.0, 200.0, 12.0 }, { "500 m", 500.0, 200.0, 45.0 } };
		const JsonRecipe Was = Cut(R);
		for (const View_& V : Views)
		{
			const double Px = 0.5 * Wide / (V.Off * std::tan(0.5 * V.Lens * 3.14159265358979323846 / 180.0)); // (pixels a metre there)
			const int Plane = static_cast<int>(0.5 * Wide + V.Behind * Px);
			const std::vector<Change> Out_ = { { 0.0, "fire" }, { 18.0, "doused" }, { 20.0, "streak" } }, Catches = { { 0.0, "smoke" }, { 14.0, "fire" } }, Stops = { { 0.0, "fire" }, { 18.0, "stop" } };
			const std::vector<double> Then = { 18.6, 19.3, 20.2, 21.0, 22.0, 23.0, 26.0 };
			{
				const std::vector<Seen> S = Play(R, Out_, Then, V.Off, V.Behind, V.Lens);
				const double Is = MostStep(S, 0, Plane - 40);
				Check(Is < 1.3, (std::string("a fire put out, ") + V.Name + ": no step in the trail at any of seven moments").c_str(), Fmt("the most %.2f px (before the mend: %.1f)", Is, V.Off > 1000.0 ? 10.6 : 10.3));
				// (right after, the smoke is one with the aircraft: the white puff takes the line on)
				double Least = 1.0e9;
				const Seen& First = S.front();
				for (int X = 0; X < Plane - static_cast<int>(30.0 * Px); ++X)
				{
					Least = std::min(Least, First.Took[static_cast<size_t>(X)]);
				}
				Check(Least > 2.0, (std::string("  0.6 s after, ") + V.Name + ": no gap between the black smoke and the white").c_str(), Fmt("the least %.1f px of black in a column", Least));
			}
			{
				const std::vector<Seen> S = Play(R, Catches, { 14.6, 16.0, 18.0, 20.0, 24.0, 28.0 }, V.Off, V.Behind, V.Lens);
				const double Is = MostStep(S, 0, Plane - static_cast<int>(60.0 * Px));
				Check(Is < 0.9, (std::string("smoke that catches fire, ") + V.Name + ": it goes over with no step").c_str(), Fmt("the most %.2f px", Is));
			}
			{
				const std::vector<Seen> S = Play(R, Stops, { 19.6, 20.5, 22.0, 24.0 }, V.Off, V.Behind + 300.0, V.Lens), W = Play(Was, Stops, { 19.6, 20.5, 22.0, 24.0 }, V.Off, V.Behind + 300.0, V.Lens);
				const double Is = MostStep(S, 0, Wide), Old = MostStep(W, 0, Wide);
				Check(Is < 0.9 && Old > 2.0, (std::string("a trail stopped, ") + V.Name + ": it frays to nothing, no square end").c_str(), Fmt("the most %.2f px (as cut: %.2f)", Is, Old));
			}
		}
	}

	/** (AIR-SCENE.md item 175) A dead engine that burns off the last of its oil: the smoke right behind it goes down to nothing
	 * by the time the scene stops the trail, and the trail shows no step where it changed. */
	void Spent(const JsonRecipe& R)
	{
		std::printf("a dead engine's oil runs out\n");
		for (const char* First : { "oil", "glycol", "streak" })
		{
			const double Lens = 45.0, Off = 500.0, Behind = 200.0, Px = 0.5 * Wide / (Off * std::tan(0.5 * Lens * 3.14159265358979323846 / 180.0));
			const int Plane = static_cast<int>(0.5 * Wide + Behind * Px);
			const std::vector<double> Looks = { 9.5, 11.0, 13.0, 15.0, 17.0, 19.0, 21.0, 23.0, 23.9, 24.1 };
			const std::vector<Seen> S = Play(R, { { 0.0, First }, { 10.0, "spent" }, { 24.0, "stop" } }, Looks, Off, Behind, Lens);
			auto Close = [&](size_t I)
			{
				double Sum = 0.0;
				int N = 0;
				for (int X = Plane - static_cast<int>(90.0 * Px); X < Plane - static_cast<int>(20.0 * Px); ++X, ++N)
				{
					Sum += S[I].Took[static_cast<size_t>(std::max(X, 0))];
				}
				return Sum / std::max(N, 1);
			};
			// (coolant is white: against this sky it takes no light away, and what is left of it is held to 2 px of black)
			const bool bWhite = Close(0) < 0.0;
			const double Full = bWhite ? 2.0 : Close(0), Late = Close(8);
			bool bNever = true; // (in puffs, but never thicker than it was)
			for (size_t I = 2; I < S.size() && !bWhite; ++I)
			{
				bNever = bNever && Close(I) < 1.05 * Full;
			}
			Check(Full > 0.5 && Late < 0.06 * Full && Close(6) < 0.45 * Full && bNever, (std::string(First) + ", then spent: thinner and thinner behind the engine, and nothing at the end").c_str(),
				Fmt("%.2f px of black in a column, %.2f after 11 s, %.3f after 14", Full, Close(6), Late));
			Check(MostStep(S, 0, Plane - 40) < 1.3, (std::string(First) + ", then spent: no step in the trail at any of ten moments").c_str(), Fmt("the most %.2f px", MostStep(S, 0, Plane - 40)));
		}
	}

	void Kept(const JsonRecipe& R)
	{
		std::printf("what does not fray\n");
		// (handed to the air battle's other kit: this one's smoke stands as it was laid, up to where the other's begins)
		const std::vector<double> Looks = { 21.0 };
		const Seen Hand = Play(R, { { 0.0, "fire" }, { 18.0, "hand over" } }, Looks, 2500.0, 400.0, 12.0).front();
		const Seen Stop = Play(R, { { 0.0, "fire" }, { 18.0, "stop" } }, Looks, 2500.0, 400.0, 12.0).front();
		double HandAll = 0.0, StopAll = 0.0;
		for (size_t X = 0; X < Hand.Took.size(); ++X)
		{
			HandAll += Hand.Took[X];
			StopAll += Stop.Took[X];
		}
		Check(HandAll > 1.3 * StopAll, "a trail handed to the other kit keeps its smoke to its end", Fmt("%.0f px of black, %.0f when it stops for good", HandAll, StopAll));
		// (stopped, and lit again: what comes after is new smoke, never frayed with the old)
		const Seen Again = Play(R, { { 0.0, "fire" }, { 10.0, "stop" }, { 14.0, "fire" } }, { 22.0 }, 2500.0, 200.0, 12.0).front();
		double Least = 1.0e9;
		const double Px = 0.5 * Wide / (2500.0 * std::tan(6.0 * 3.14159265358979323846 / 180.0));
		const int Plane = static_cast<int>(0.5 * Wide + 200.0 * Px);
		for (int X = Plane - static_cast<int>(350.0 * Px); X < Plane - static_cast<int>(40.0 * Px); ++X)
		{
			Least = std::min(Least, Again.Took[static_cast<size_t>(std::max(X, 0))]);
		}
		Check(Least > 2.0, "a trail stopped and started again lays its smoke in full", Fmt("the least %.1f px of black in a column", Least));
	}

	enum class Pass { Never, Anew, Joined };

	/** An aircraft that smokes as Kind passes from one kit to the other 12 s on (never; stopped there and started here; or
	 * joined, TrailTake), going Faster metres a second each second from then on, and gone EndsAt. The eye stands still
	 * abeam of the place it passed. */
	std::vector<Seen> Passes(const JsonRecipe& R, const char* Kind, Pass How, double Faster, double EndsAt, const std::vector<double>& Looks)
	{
		std::array<Battle, 2> Fx;
		for (Battle& Kit : Fx)
		{
			Kit.Setup(&R, +[](void*, double, double) { return -6000.0; }, nullptr, 7);
			Kit.SetWind(Vec());
			Kit.SetDrawBeyond(1.0e6);
			Kit.SetSky(0.75f, 0.78f, 0.82f);
		}
		const double PassAt = 12.0;
		const Battle::View V = Abeam(Vec(Speed * PassAt, 0.0, 0.0), 500.0, 0.0, 45.0);
		std::vector<Seen> Out;
		size_t In = 0;
		bool bOn = true;
		double X = 0.0, Goes = Speed, Last = 0.0;
		for (int F = 0; Out.size() < Looks.size(); ++F)
		{
			const double T = F / 30.0;
			Goes = Speed + Faster * std::max(0.0, T - PassAt);
			X += Goes * (T - Last);
			Last = T;
			const Vec At(X, 0.0, 0.0), Vel(Goes, 0.0, 0.0);
			if (F == 0)
			{
				Fx[0].TrailStart(T, 1, At, Vel, Kind, 31.6);
			}
			if (In == 0 && T >= PassAt && How != Pass::Never)
			{
				if (How == Pass::Anew)
				{
					In = 1;
					Fx[0].TrailStop(1, true);
					Fx[1].TrailStart(0.0, 1, At, Vel, Kind, 31.6);
				}
				else if (Fx[1].TrailTake(Fx[0], T, 1, At, Vel) == Battle::Handover::Yes)
				{
					In = 1;
				}
				else if (T > PassAt + 1.0)
				{
					Check(false, "a trail is taken over from the other kit within a second", Kind);
					return {};
				}
			}
			if (bOn && T >= EndsAt)
			{
				bOn = false;
				Fx[In].TrailStop(1);
			}
			if (bOn)
			{
				Fx[In].TrailMove(T, 1, At, Vel);
			}
			if (How == Pass::Joined && In == 1)
			{
				Fx[1].TrailTell(Fx[0], 1);
			}
			const int First = Fx[0].Draw(T, V), Second = Fx[1].Draw(T, V);
			if (T + 1e-6 >= Looks[Out.size()])
			{
				Out.push_back(Look({ { &Fx[0], First }, { &Fx[1], Second } }, V));
			}
		}
		return Out;
	}

	/** (AIR-SCENE.md item 203) Smoke that passes the clouds' base: one line of smoke though two kits draw it. */
	void Joined(const JsonRecipe& R)
	{
		std::printf("smoke that passes from one kit to the other\n");
		// (from when the aircraft's own fresh smoke, thickening as it leaves the engine, is past the place)
		const std::vector<double> Looks = { 15.0, 17.0, 19.0, 21.0, 23.0 };
		// (the least smoke in a column within 60 m of the place it passed, as a share of what a trail of one kit has there)
		auto Least = [](const std::vector<Seen>& S, const std::vector<Seen>& One, size_t From)
		{
			double Share = 1.0e9;
			const int Mid = Wide / 2, Reach = static_cast<int>(60.0 * 0.5 * Wide / (500.0 * std::tan(22.5 * 3.14159265358979323846 / 180.0)));
			for (size_t I = From; I < S.size(); ++I)
			{
				double Is = 1.0e9, Ought = 0.0;
				for (int X = Mid - Reach; X < Mid + Reach; X += 4)
				{
					double Here = 0.0, There = 0.0; // (over four columns: a knot in the one is not in the other)
					for (int K = 0; K < 4; ++K)
					{
						Here += S[I].Took[static_cast<size_t>(X + K)];
						There += One[I].Took[static_cast<size_t>(X + K)];
					}
					Is = std::min(Is, Here);
					Ought += There * 4.0 / (2.0 * Reach);
				}
				Share = std::min(Share, Is / std::max(Ought, 1e-9));
			}
			return Share;
		};
		for (const char* Kind : { "fire", "smoke", "streak" })
		{
			const std::vector<Seen> One = Passes(R, Kind, Pass::Never, 0.0, 1.0e9, Looks), Now = Passes(R, Kind, Pass::Joined, 0.0, 1.0e9, Looks), Was = Passes(R, Kind, Pass::Anew, 0.0, 1.0e9, Looks);
			const double Is = Least(Now, One, 0), Old = Least(Was, One, 2);
			Check(Is > 0.35 && Old < 0.1, (std::string(Kind) + ": no gap where it passed, at five moments").c_str(), Fmt("the least there %.2f of a whole trail's (started anew: %.2f)", Is, Old));
			// (60 m either side of the join: nearer the aircraft the young smoke has steep sides of its own)
			const int Mid = Wide / 2, Reach = 130;
			const double Steep = MostStep(Now, Mid - Reach, Mid + Reach);
			Check(Steep < 0.6, (std::string(Kind) + ": no step where it passed").c_str(), Fmt("the most %.2f px", Steep));
		}
		{
			// (a fall that gathers speed: the row's life is squeezed shorter for the smoke laid since, and what was left in the
			// other kit has to go with it, not hang on behind it with a square end)
			const std::vector<double> Late = { 22.0, 24.0, 26.0, 28.0, 30.0, 32.0, 34.0, 36.0, 38.0 };
			const std::vector<Seen> S = Passes(R, "fire", Pass::Joined, 12.0, 20.0, Late);
			Check(MostStep(S, 0, Wide) < 1.3, "a fall that gathers speed: its smoke thins and goes with no end standing", Fmt("the most %.2f px", MostStep(S, 0, Wide)));
		}
		{
			const std::vector<Seen> S = Passes(R, "fire", Pass::Joined, 0.0, 13.0, { 14.6, 16.0, 18.0, 20.0, 24.0 });
			Check(MostStep(S, 0, Wide) < 1.3, "gone a second after it passed: both kits' smoke thins to its end", Fmt("the most %.2f px", MostStep(S, 0, Wide)));
		}
		{
			// (the scene stops an aircraft's trail and starts it again in one moment as it begins to fall)
			const std::vector<Change> Plan = { { 0.0, "smoke" }, { 12.0, "stop" }, { 12.0, "fire" } };
			const std::vector<double> Then = { 13.0, 15.0, 17.0, 19.0 };
			const std::vector<Seen> S = Play(R, Plan, Then, 500.0, 200.0, 60.0);
			const double Px = 0.5 * Wide / (500.0 * std::tan(30.0 * 3.14159265358979323846 / 180.0));
			double None = 1.0e9;
			for (size_t I = 0; I < S.size(); ++I)
			{
				const int Mid = static_cast<int>(0.5 * Wide + (200.0 - Speed * (Then[I] - 12.0)) * Px);
				for (int X = std::max(Mid - 40, 0); X < std::min(Mid + 40, Wide); ++X)
				{
					None = std::min(None, S[I].Took[static_cast<size_t>(X)]);
				}
			}
			Check(None > 0.5, "stopped and lit again in one moment: it goes on, no gap", Fmt("the least %.2f px of black in a column", None));
		}
	}

	void Folds(const JsonRecipe& R)
	{
		std::printf("a strip never folds over itself\n");
		double Most = 0.0;
		for (const char* Kind : { "smoke", "oil", "streak" })
		{
			for (const Seen& S : Play(R, { { 0.0, Kind } }, { 10.0, 14.0, 18.0, 22.0, 26.0 }, 2500.0, 450.0, 20.0))
			{
				Most = std::max(Most, S.Folded);
			}
		}
		Check(Most < 0.5, "three trails, five moments: no fan laid back over itself (a dark ruled line)", Fmt("the most %.2f px folded in one piece", Most));
	}

	// -----------------------------------------------------------------------------------------------------------------

	/** One bomb far below, as the air battle lays each: its body's pieces, 3 s after it struck. */
	struct Burst
	{
		size_t Pieces = 0;
		double Widest = 0.0, Off = 0.0, Dark = 0.0;
	};

	std::vector<Burst> Stick(const JsonRecipe& R, const char* Ground, int Bombs)
	{
		std::vector<Burst> Out;
		for (int K = 0; K < Bombs; ++K)
		{
			Battle Fx;
			Fx.Setup(&R, &FxLamps::Flat, nullptr, 7);
			Fx.SetWind(Vec());
			Fx.SetDrawBeyond(1.0e6);
			const Vec At(13.0 * K, 0.0, 0.0);
			Fx.BombStick(1.0, 100 + K, At, At, 1, "medium", Ground);
			Battle::View V = FxLamps::Looking(Vec(-1500.0, 0.0, 4400.0), Vec());
			for (int F = 0; F <= 30; ++F)
			{
				Fx.Draw(1.0 + F / 10.0, V);
			}
			Burst B;
			double All = 0.0;
			for (const Bit& P : Fx.Bits)
			{
				if (P.bLight || P.FarRep < 2)
				{
					continue;
				}
				const double Rad = P.R1;
				++B.Pieces;
				B.Widest = std::max(B.Widest, Rad);
				B.Off = std::max(B.Off, std::hypot(P.From.X - At.X, P.From.Y - At.Y));
				B.Dark += static_cast<double>(P.Col.G) * Rad;
				All += Rad;
			}
			B.Dark /= std::max(All, 1e-9);
			Out.push_back(B);
		}
		return Out;
	}

	/** How many seconds the far form of one bomb's cloud is held, seen from far above. */
	int Hangs(const JsonRecipe& R, const char* Ground)
	{
		Battle Fx;
		Fx.Setup(&R, &FxLamps::Flat, nullptr, 7);
		Fx.SetWind(Vec());
		Fx.SetDrawBeyond(1.0e6);
		Fx.BombStick(1.0, 100, Vec(), Vec(), 1, "bomb500", Ground);
		const Battle::View V = FxLamps::Looking(Vec(-1500.0, 0.0, 4400.0), Vec());
		int Last = 0;
		for (int F = 1; F <= 150; ++F)
		{
			Fx.Draw(1.0 + F, V);
			for (const Bit& P : Fx.Bits)
			{
				Last = P.FarRep >= 2 ? F : Last;
			}
		}
		return Last;
	}

	void Bombs(const JsonRecipe& R)
	{
		std::printf("the bombs' bursts far below\n");
		JsonRecipe Was = R;
		for (const char* Part : { "crown", "body", "veil", "skirt", "column", "foam", "mist" })
		{
			Was.Numbers[std::string("far.bombs.") + Part + ".loose.on"] = 0.0;
		}
		Was.Numbers["far.bombs.ground_light.town"] = Was.Numbers["far.bombs.ground_light.water"] = 1.0;
		Was.Numbers["far.bombs.ground_lingers.town"] = 1.0;
		const std::vector<Burst> Now = Stick(R, "town", 12), Old = Stick(Was, "town", 12), Earth = Stick(R, "earth", 12), EarthWas = Stick(Was, "earth", 12);
		auto Range = [](const std::vector<Burst>& All, double Burst::*What)
		{
			double Least = 1.0e18, Most = -1.0e18;
			for (const Burst& B : All)
			{
				Least = std::min(Least, B.*What);
				Most = std::max(Most, B.*What);
			}
			return std::make_pair(Least, Most);
		};
		auto Mean = [](const std::vector<Burst>& All, double Burst::*What)
		{
			double Sum = 0.0;
			for (const Burst& B : All)
			{
				Sum += B.*What;
			}
			return Sum / static_cast<double>(All.size());
		};
		const auto W = Range(Now, &Burst::Widest), Ww = Range(Old, &Burst::Widest);
		Check(!Now.empty() && Now.front().Pieces > 0 && W.second > 1.5 * W.first, "twelve bombs of one stick: no two clouds of a size", Fmt("the widest %.0f to %.0f m across (as before: %.0f)", 2.0 * W.first, 2.0 * W.second, 2.0 * Ww.second));
		const auto O = Range(Now, &Burst::Off), Oo = Range(Old, &Burst::Off);
		Check(O.second > 10.0 && O.second > 2.0 * Oo.second, "  nor in one row: their clouds stand off the line they fell on", Fmt("up to %.0f m (as before: %.0f)", O.second, Oo.second));
		size_t Least = 1000, Most = 0;
		for (const Burst& B : Now)
		{
			Least = std::min(Least, B.Pieces);
			Most = std::max(Most, B.Pieces);
		}
		Check(Most > Least && Most <= Old.front().Pieces + 3, "  one to three smaller clouds roll out of each, no more", Fmt("%.0f to %.0f pieces a bomb (as before: %.0f)", static_cast<double>(Least), static_cast<double>(Most), static_cast<double>(Old.front().Pieces)));
		Check(Mean(Now, &Burst::Dark) < 0.65 * Mean(Old, &Burst::Dark), "a town's dust far below is no longer snow white", Fmt("%.2f of its light, was %.2f", Mean(Now, &Burst::Dark), Mean(Old, &Burst::Dark)));
		Check(std::fabs(Mean(Earth, &Burst::Dark) / Mean(EarthWas, &Burst::Dark) - 1.0) < 0.25, "  and earth's is as it was", Fmt("%.3f, was %.3f", Mean(Earth, &Burst::Dark), Mean(EarthWas, &Burst::Dark)));
		size_t Same = 0;
		for (const Burst& B : Old)
		{
			Same += B.Pieces == Old.front().Pieces ? 1u : 0u;
		}
		Check(Same == Old.size(), "with the keys out every bomb lays the same pieces, as before", Fmt("%.0f of %.0f", static_cast<double>(Same), static_cast<double>(Old.size())));
		// (item 154: a river's spouts are water in the light of a dark day, no white balls)
		const std::vector<Burst> Sea = Stick(R, "water", 3), SeaWas = Stick(Was, "water", 3);
		Check(Sea.front().Pieces > 0 && Mean(Sea, &Burst::Dark) > 0.9 * Mean(Now, &Burst::Dark) && Mean(Sea, &Burst::Dark) < 0.6 * Mean(SeaWas, &Burst::Dark), "a bomb in the river throws up water, no whiter than a town's dust is pale", Fmt("%.2f of its light, was %.2f", Mean(Sea, &Burst::Dark), Mean(SeaWas, &Burst::Dark)));
		// (and a town's dust does not hang before its fires for minutes)
		const int Town = Hangs(R, "town"), TownWas = Hangs(Was, "town"), Field = Hangs(R, "earth"), FieldWas = Hangs(Was, "earth");
		Check(Town + 10 < TownWas && Town > 30 && Field == FieldWas, "a town's dust is gone sooner from before its fires, and earth's hangs as it did", Fmt("%.0f s, was %.0f; earth's %.0f", Town, TownWas, Field));
	}
}

int main(int Argc, char** Argv)
{
	JsonRecipe R;
	if (Argc < 2 || !FxLamps::LoadRecipe(Argv[1], R))
	{
		std::printf("air_ends_test <battle-fx.json>\n");
		return 2;
	}
	Ends(R);
	Spent(R);
	Kept(R);
	Joined(R);
	Folds(R);
	Bombs(R);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
