// The water a ship heaps up (Battle/FleetWake) has no steps in it: a step shows on the sea as a straight dark line beside
// her wake. Her waves are worked out lane by lane along her path, so anything taken at a lane's middle alone, or cut off
// at the edge of what is drawn, makes one; and so does a bend in her path, where the lines across it meet.
//
// And the pictures of the wakes astern that are kept for up to half a second (FleetWake::Rota): with the battle paused, run
// on at eight times its pace, stepped back, the camera cut away or gone to another size, a picture drawn over them is the one
// that would have been drawn whole, and none is ever asked to lie where they do not reach.
//
// And the sea's sheet (FleetSwell::FanFor) reaches past the picture's lower corners: the waves push its edges to and fro, and
// from low over a rough sea a corner of the picture had no water in it. Built and run by run.sh.
#include "Battle/FleetSwell.h"
#include "Battle/FleetWake.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

namespace
{
	/** A ship that weaves for ten minutes: her heading swings by Swing (radians) to each side in Beat seconds, and she shakes a
	 * little, as the battle's ships do. */
	FleetWake::Ship Weaving(int Key, double X, double Y, double Now, double Speed, double Swing, double Beat)
	{
		FleetWake::Ship Her;
		Her.Key = Key;
		Her.Long = 110.0;
		Her.Beam = 11.0;
		Her.Speed = Speed;
		Her.Made = 1.0;
		auto Way = [&](double T) { return 0.4 * Key + Swing * std::sin(6.2831853 * T / Beat + Key) + 0.012 * std::sin(1.7 * T); };
		double Sx = 0.0, Sy = 0.0, Along = 0.0;
		constexpr double Tick = 0.05;
		for (int K = 0; K * Tick <= Now; ++K)
		{
			const double T = K * Tick;
			if (K % 17 == 0 || (K + 1) * Tick > Now)
			{
				FleetWake::Step P;
				P.X = Sx;
				P.Y = Sy;
				P.T = T;
				P.Along = Along;
				P.Speed = Speed;
				Her.Path.push_back(P);
			}
			if ((K + 1) * Tick <= Now)
			{
				Sx += Speed * Tick * std::cos(Way(T));
				Sy += Speed * Tick * std::sin(Way(T));
				Along += Speed * Tick;
			}
		}
		Her.AheadX = std::cos(Way(Now));
		Her.AheadY = std::sin(Way(Now));
		for (FleetWake::Step& P : Her.Path)
		{
			P.X += X;
			P.Y += Y;
		}
		Her.X = Her.Path.back().X + 0.48 * Her.Long * Her.AheadX;
		Her.Y = Her.Path.back().Y + 0.48 * Her.Long * Her.AheadY;
		return Her;
	}

	/** How far the edges of the sea's sheet come into the picture at the worst, as a share of its half width (0: never), over
	 * eyes from 2 to 25 m up in seas of 5 to 17 m/s, held a metre and a half over the water as the battle holds them. */
	double EdgesInSight(int& OutPictures, int& OutHoled)
	{
		using namespace FleetSwell;
		constexpr double Deg = Pi / 180.0;
		constexpr double Eyes[][2] = { { 2.0, 60.0 }, { 2.0, 30.0 }, { 3.0, 85.0 }, { 4.0, 60.0 }, { 4.0, 8.0 }, { 6.0, 45.0 }, { 12.0, 60.0 }, { 25.0, 30.0 } }; // (metres up, the lens in degrees)
		std::mt19937 Deal(20261225u);
		std::uniform_real_distribution<double> Any(0.0, 1.0);
		double Worst = 0.0;
		OutPictures = OutHoled = 0;
		for (const double Wind : { 5.0, 9.0, 13.0, 17.0 })
		{
			Weather Told;
			Told.Wind = Wind;
			Told.Toward = 200.0 * Deg;
			Told.Seed = 5;
			Field Sea;
			Sea.Begin(Told);
			for (int Moment = 0; Moment < 4; ++Moment)
			{
				Sheet Made[Bands];
				const Sheet* Frames[Bands];
				for (int B = 0; B < Bands; ++B)
				{
					Sea.Make(B, 20.0 + 25.0 * Moment, nullptr, Made[B]);
					Frames[B] = &Made[B];
				}
				// (where the waves have pushed a place of the still sea, by the nearest of their own points)
				auto Pushed = [&](double X, double Y, double (&Out)[3])
				{
					Out[0] = X;
					Out[1] = Y;
					Out[2] = 0.0;
					for (int B = 0; B < Bands; ++B)
					{
						const double C = std::cos(Sea.Lies(B)), S = std::sin(Sea.Lies(B)), Cell = Sea.Length(B) / N;
						auto Turned = [](double At) { const int I = static_cast<int>(std::fmod(std::floor(At), N)); return static_cast<size_t>(I < 0 ? I + N : I); };
						const size_t K = Turned((Y * C - X * S) / Cell) * N + Turned((X * C + Y * S) / Cell);
						Out[0] += static_cast<double>(Made[B].East[K]);
						Out[1] += static_cast<double>(Made[B].North[K]);
						Out[2] += static_cast<double>(Made[B].Up[K]);
					}
				};
				for (int Place = 0; Place < 60; ++Place)
				{
					const double X = 5000.0 * Any(Deal), Y = 5000.0 * Any(Deal), Facing = 2.0 * Pi * Any(Deal), Pitch = (20.0 * Any(Deal) - 14.0) * Deg, Water = Sea.HeightAt(Frames, X, Y);
					for (const double (&Eye)[2] : Eyes)
					{
						const double Up = std::max(Eye[0], Water + 1.5), HalfWide = 0.5 * Eye[1] * Deg, HalfHigh = std::atan(std::tan(HalfWide) * 0.625);
						const Fan Laid = FanFor(Up, Facing, Pitch, HalfWide, HalfHigh, 1.2 * Sea.Significant());
						if (Laid.Span > 2.0 * Pi - 1e-6)
						{
							continue; // (all round the eye: it has no edges)
						}
						const double Fx = std::cos(Facing) * std::cos(Pitch), Fy = std::sin(Facing) * std::cos(Pitch), Fz = std::sin(Pitch), Rx = std::sin(Facing), Ry = -std::cos(Facing);
						const double Ux = Ry * Fz, Uy = -Rx * Fz, Uz = Rx * Fy - Ry * Fx, FootX = X - std::cos(Facing) * Laid.Back, FootY = Y - std::sin(Facing) * Laid.Back;
						double In = 0.0;
						auto Look = [&](double Way, double Off)
						{
							double At[3];
							Pushed(FootX + std::cos(Way) * Off, FootY + std::sin(Way) * Off, At);
							const double A = At[0] - X, B = At[1] - Y, C = At[2] - Up, Ahead = A * Fx + B * Fy + C * Fz;
							if (Ahead > 0.1)
							{
								const double Side = std::fabs(A * Rx + B * Ry) / Ahead / std::tan(HalfWide), High = std::fabs(A * Ux + B * Uy + C * Uz) / Ahead / std::tan(HalfHigh);
								In = std::max(In, std::min(1.0 - Side, 1.0 - High));
							}
						};
						for (double Off = Laid.Near; Off < 400.0; Off += 0.25 + 0.02 * Off)
						{
							Look(Laid.Left, Off);
							Look(Laid.Left + Laid.Span, Off);
						}
						for (int K = 0; K <= 24; ++K)
						{
							Look(Laid.Left + Laid.Span * K / 24.0, Laid.Near);
						}
						++OutPictures;
						OutHoled += In > 0.0 ? 1 : 0;
						Worst = std::max(Worst, In);
					}
				}
			}
		}
		return Worst;
	}
}

int main()
{
	using namespace FleetWake;
	int Failed = 0, Checks = 0;
	for (const double Speed : { 9.0, 13.0, 17.5 })
	{
		for (const double Long : { 110.0, 190.0 })
		{
			for (const double Size : { 340.0, 700.0 })
			{
				Scene Of;
				Of.Now = 600.0;
				Ship Her;
				Her.Key = 1;
				Her.AheadX = 1.0;
				Her.AheadY = 0.0;
				Her.Long = Long;
				Her.Beam = 0.1 * Long;
				Her.Speed = Speed;
				Her.Made = 1.0;
				Her.bUnderWay = true;
				for (double T = 0.0; T <= Of.Now; T += 1.0)
				{
					Step P;
					P.X = -0.48 * Long - (Of.Now - T) * Speed;
					P.Y = 0.0;
					P.T = T;
					P.Along = T * Speed;
					P.Made = 1.0;
					P.Speed = Speed;
					Her.Path.push_back(P);
				}
				Of.Ships.push_back(Her);
				Window In(1024);
				In.Draw(Of, -0.45 * Size, 0.2 * Size, Size);
				// (clear of the breaking wave at her side and of the water her screws heap up, which are steep of themselves)
				const double Cell = Size / 1024.0, Least = 2.2 * Her.Beam;
				double Steepest = 0.0, Highest = 0.0, Aft = 0.0, Off = 0.0;
				for (double Y = -0.29 * Size; Y < 0.69 * Size; Y += 2.0 * Cell)
				{
					for (double X = -0.94 * Size; X < 0.04 * Size; X += 2.0 * Cell)
					{
						if (std::fabs(Y) < Least)
						{
							continue;
						}
						const double Up = In.UpAt(X, Y);
						const double Here = std::max(std::fabs(In.UpAt(X + 2.0 * Cell, Y) - Up), std::fabs(In.UpAt(X, Y + 2.0 * Cell) - Up)) / (2.0 * Cell);
						Highest = std::max(Highest, std::fabs(Up));
						if (Here > Steepest)
						{
							Steepest = Here;
							Aft = 0.5 * Long - X;
							Off = Y;
						}
					}
				}
				const bool bGood = Steepest < 0.22 && Highest > 0.1;
				++Checks;
				Failed += bGood ? 0 : 1;
				std::printf("  %s  %.0f m long at %.1f m/s, a window of %.0f m: waves to %.2f m, the steepest place %.2f (%.0f m aft, %.0f m off)\n", bGood ? "ok  " : "FAIL", Long, Speed, Size, Highest, Steepest, Aft, Off);
			}
		}
	}
	// The same behind a ship that weaves, at three moments: the steepest place away from her and from her churned water.
	for (const double Swing : { 0.25, 0.5, 0.9 })
	{
		double Steepest = 0.0, Where[2] = { 0.0, 0.0 };
		for (const double Now : { 300.0, 311.0, 325.0 })
		{
			Scene Of;
			Of.Now = Now;
			Of.Ships.push_back(Weaving(1, 0.0, 0.0, Now, 17.0, Swing, 90.0));
			const Ship& Her = Of.Ships.front();
			const double Size = 900.0;
			Window In(1024);
			In.Draw(Of, Her.X - 350.0 * Her.AheadX, Her.Y - 350.0 * Her.AheadY, Size);
			const double Cell = Size / 1024.0;
			for (double Y = -0.48 * Size; Y < 0.48 * Size; Y += 2.0 * Cell)
			{
				for (double X = -0.48 * Size; X < 0.48 * Size; X += 2.0 * Cell)
				{
					const double Px = In.MiddleX() + X, Py = In.MiddleY() + Y;
					if (std::hypot(Px - Her.X, Py - Her.Y) < 2.0 * Her.Long)
					{
						continue;
					}
					const double Up = In.UpAt(Px, Py);
					const double Here = std::max(std::fabs(In.UpAt(Px + 2.0 * Cell, Py) - Up), std::fabs(In.UpAt(Px, Py + 2.0 * Cell) - Up)) / (2.0 * Cell);
					if (Here <= Steepest)
					{
						continue;
					}
					double Off = 1.0e9;
					for (const Step& P : Her.Path)
					{
						Off = std::min(Off, std::hypot(P.X - Px, P.Y - Py));
					}
					if (Off > 3.0 * Her.Beam)
					{
						Steepest = Here;
						Where[0] = Px - Her.X;
						Where[1] = Py - Her.Y;
					}
				}
			}
		}
		const bool bGood = Steepest < 0.26;
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  a ship that weaves by %.0f degrees: the steepest place beside her wake %.2f (%.0f m and %.0f m from her)\n", bGood ? "ok  " : "FAIL", Swing * 57.3, Steepest, Where[0], Where[1]);
	}

	// The kept wakes, through all that a battle and its camera do.
	{
		Rota Turns(256);
		Window Whole(256), Over(256);
		std::shared_ptr<Rota::Job> Making;
		double Now = 200.0, Most = 0.0, Hurried = 0.0, MostShare = 0.0, LeastShare = 1.0;
		int Pictures = 0, Shared = 0, Paused = 0, Drawn = 0, Bad = 0;
		for (int Frame = 0; Frame < 260; ++Frame)
		{
			// (each picture a thirtieth of a second: at its own pace, paused, at eight times it, stepped back twenty seconds, again at its own)
			const double Rate = Frame < 70 ? 1.0 : Frame < 110 ? 0.0 : Frame < 170 ? 8.0 : 1.0;
			Now += Rate / 30.0;
			if (Frame == 200)
			{
				Now -= 20.0;
			}
			Scene Of;
			Of.Now = Now;
			for (int K = 0; K < 3; ++K)
			{
				Of.Ships.push_back(Weaving(K, 60.0 * K, 130.0 * K, Now, 12.0 + 2.0 * K, 0.5, 80.0));
			}
			Of.Ships.back().bUnderWay = false;
			const Ship& On = Of.Ships[Frame > 150 ? 1 : 0]; // (a cut to another ship)
			const double Size = Frame > 40 && Frame < 60 ? 350.0 : 280.0, X = On.X - 60.0 + 0.4 * Frame, Y = On.Y + 20.0;
			if (Frame == 151)
			{
				Turns.Clear();
				Making.reset();
			}
			if (Making && Frame % 2 == 0)
			{
				Turns.Done(Making);
				Making.reset();
			}
			if (!Making)
			{
				Making = Turns.Next(Now, Rate, X, Y, Size, 12.0, 0.0, Of);
				if (Making)
				{
					Making->Draw();
					++Drawn;
					Paused += Frame > 80 && Frame < 110 ? 1 : 0;
				}
			}
			++Pictures;
			const Rota::Pair Pair = Turns.For(Now, X, Y, Size);
			if (!Pair.Any())
			{
				continue;
			}
			++Shared;
			MostShare = std::max(MostShare, Pair.Share);
			LeastShare = std::min(LeastShare, Pair.Share);
			Whole.Draw(Of, X, Y, Size);
			const Parting By = Pair.Shared();
			Window::Strip Half[2];
			Over.Begin(X, Y, Size);
			for (int K = 0; K < 2; ++K)
			{
				Over.Lay(Of, 128 * K, 128 * (K + 1), Half[K], &By);
				Over.LayKept(*Pair.First, *Pair.Second, Pair.Share, Half[K]);
			}
			Over.Finish(Half, 2);
			for (int K = 0; K < 64 * 64; ++K)
			{
				const double Px = X + ((K % 64) / 64.0 - 0.5) * 0.95 * Size, Py = Y + ((K / 64) / 64.0 - 0.5) * 0.95 * Size;
				const double Off = std::fabs(Whole.UpAt(Px, Py) - Over.UpAt(Px, Py));
				Bad += Off < 10.0 ? 0 : 1; // (not a number is not under ten either)
				// (at eight times its pace, and until the last pictures of that are used up, two kept ones lie a second and a half
				// of the battle apart: her waves are eased over more of their length, and may be a little lower than they should)
				double& Worst = Frame >= 110 && Frame < 200 ? Hurried : Most;
				Worst = std::max(Worst, Off);
			}
		}
		const bool bGood = Bad == 0 && Most < 0.12 && Hurried < 0.4 && Shared > Pictures / 2 && LeastShare >= 0.0 && MostShare <= 1.0;
		const bool bQuiet = Paused <= 1;
		Checks += 2;
		Failed += (bGood ? 0 : 1) + (bQuiet ? 0 : 1);
		std::printf("  %s  kept wakes: %d of %d pictures over them, at the most %.3f m from the one drawn whole (%.3f m in haste), shares from %.2f to %.2f\n", bGood ? "ok  " : "FAIL", Shared, Pictures, Most, Hurried, LeastShare, MostShare);
		std::printf("  %s  kept wakes: %d drawn in all, %d of them while the battle stood still\n", bQuiet ? "ok  " : "FAIL", Drawn, Paused);
	}
	{
		int Pictures = 0, Holed = 0;
		const double Worst = EdgesInSight(Pictures, Holed);
		const bool bGood = Holed == 0 && Pictures > 5000;
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  the sea's sheet: its edges stand in %d of %d pictures (at the worst %.2f of the half width)\n", bGood ? "ok  " : "FAIL", Holed, Pictures, Worst);
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
