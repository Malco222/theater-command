// The water a ship heaps up (Battle/FleetWake) has no steps in it: a step shows on the sea as a straight dark line beside
// her wake. Her waves are worked out lane by lane along her path, so anything taken at a lane's middle alone, or cut off
// at the edge of what is drawn, makes one; and so does a bend in her path, where the lines across it meet.
//
// And the pictures of the wakes astern that are kept for up to half a second (FleetWake::Rota): with the battle paused, run
// on at eight times its pace, stepped back, the camera cut away or gone to another size, a picture drawn over them is the one
// that would have been drawn whole, and none is ever asked to lie where they do not reach.
//
// And the picture itself: what the last one held is gone from it, whoever draws it; many hands draw what one does; the edge of
// a long wake runs on without steps; and the oil the ships leave (Scene::Oil) lies in it once and whole.
//
// And the sea's sheet (FleetSwell::FanFor) reaches past the picture's lower corners: the waves push its edges to and fro, and
// from low over a rough sea a corner of the picture had no water in it.
//
// And the waves run (FleetSwell::Field::Make): with one sign wrong they swelled up and sank where they stood, and their crests broke
// in straight rows to the horizon. Built and run by run.sh.
#include "Battle/FleetSeaCore.h"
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

	/** A ship that has run straight east to (X, Y) for ten minutes. */
	FleetWake::Ship Straight(int Key, double X, double Y, double Now, double Long, double Speed)
	{
		FleetWake::Ship Her;
		Her.Key = Key;
		Her.X = X;
		Her.Y = Y;
		Her.AheadX = 1.0;
		Her.AheadY = 0.0;
		Her.Long = Long;
		Her.Beam = 0.1 * Long;
		Her.Speed = Speed;
		Her.Made = 1.0;
		for (double T = Now - 600.0; T <= Now; T += 1.0)
		{
			FleetWake::Step P;
			P.X = X - 0.48 * Long - (Now - T) * Speed;
			P.Y = Y;
			P.T = T;
			P.Along = (T - Now + 600.0) * Speed;
			P.Speed = Speed;
			Her.Path.push_back(P);
		}
		return Her;
	}

	/** A band of oil round (X, Y), Long metres along the way it lies (Turn, radians) and Wide across, thick all over: laid as
	 * SeaOil lays a trail, a row of points across it every few metres. */
	void Band(FleetWake::OilNet& Into, double X, double Y, double Long, double Wide, double Turn, float Thick)
	{
		constexpr int Rows = 40, Cols = 5;
		const int32_t First = static_cast<int32_t>(Into.Points.size());
		for (int R = 0; R <= Rows; ++R)
		{
			for (int C = 0; C <= Cols; ++C)
			{
				const double A = (static_cast<double>(R) / Rows - 0.5) * Long, B = (static_cast<double>(C) / Cols - 0.5) * Wide;
				FleetWake::OilPoint P;
				P.X = X + A * std::cos(Turn) - B * std::sin(Turn);
				P.Y = Y + A * std::sin(Turn) + B * std::cos(Turn);
				P.Thick = Thick;
				P.Thin = 0.5f * Thick;
				Into.Points.push_back(P);
			}
		}
		for (int R = 0; R < Rows; ++R)
		{
			for (int C = 0; C < Cols; ++C)
			{
				const int32_t A = First + R * (Cols + 1) + C, B = A + Cols + 1;
				for (const int32_t I : { A, B, B + 1, A, B + 1, A + 1 })
				{
					Into.Index.push_back(I);
				}
			}
		}
	}

	/** Whether two pictures hold the same bytes and halves, all their smaller copies too. */
	bool Same(const FleetWake::Window& A, const FleetWake::Window& B)
	{
		return A.Marks() == B.Marks() && A.Shapes() == B.Shapes();
	}
	/** Whether a picture's smaller copies hold the same oil and foam as itself, and whether nothing lies outside what it calls its
	 * own part (Window::Part), which is all that the chip is sent. */
	bool Holds(const FleetWake::Window& Of)
	{
		int First[2], Last[2];
		Of.Part(First, Last);
		double Whole[4] = {};
		size_t Put = 0;
		bool bGood = true;
		for (int L = 0; L < Of.Levels(); ++L)
		{
			const int S = Of.Side() >> L;
			double Sum[4] = {};
			for (int Y = 0; Y < S; ++Y)
			{
				for (int X = 0; X < S; ++X)
				{
					const size_t At = (Put + static_cast<size_t>(Y * S + X)) * 4;
					const bool bIn = X >= First[0] >> L && X <= Last[0] >> L && Y >= First[1] >> L && Y <= Last[1] >> L;
					for (size_t K = 0; K < 4; ++K)
					{
						Sum[K] += Of.Marks()[At + K];
						bGood = bGood && (bIn || (Of.Marks()[At + K] == 0 && Of.Shapes()[At + K] == 0));
					}
				}
			}
			for (int K = 0; K < 4; ++K)
			{
				Sum[K] /= 255.0 * S * S;
				Whole[K] = L == 0 ? Sum[K] : Whole[K];
				// (each point is rounded to a whole byte)
				bGood = bGood && std::fabs(Sum[K] - Whole[K]) < 0.5 / 255.0 + 0.004 * Whole[K];
			}
			Put += static_cast<size_t>(S) * static_cast<size_t>(S);
		}
		return bGood;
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

	/** How like the sea a second later is to this one pushed on by Along metres the way the wind blows (1: the very same). */
	double Alike(const FleetSwell::Sheet& Now, const FleetSwell::Sheet& Next, double Cell, double Way, double Along)
	{
		using namespace FleetSwell;
		const double Fx = std::cos(Way) * Along / Cell, Fy = std::sin(Way) * Along / Cell;
		double Both = 0.0, One = 0.0, Two = 0.0;
		for (int Y = 0; Y < N; ++Y)
		{
			for (int X = 0; X < N; ++X)
			{
				const double Px = X - Fx + 4.0 * N, Py = Y - Fy + 4.0 * N, U = Px - std::floor(Px), V = Py - std::floor(Py);
				const int X0 = static_cast<int>(Px) & (N - 1), Y0 = static_cast<int>(Py) & (N - 1), X1 = (X0 + 1) & (N - 1), Y1 = (Y0 + 1) & (N - 1);
				auto At = [&Now](int I, int J) { return static_cast<double>(Now.Up[static_cast<size_t>(J * N + I)]); };
				const double A = (At(X0, Y0) * (1.0 - U) + At(X1, Y0) * U) * (1.0 - V) + (At(X0, Y1) * (1.0 - U) + At(X1, Y1) * U) * V, B = static_cast<double>(Next.Up[static_cast<size_t>(Y * N + X)]);
				Both += A * B;
				One += A * A;
				Two += B * B;
			}
		}
		return Both / std::sqrt(One * Two);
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

	// One picture after another in the same Window, as a battle draws them: a crowd, one ship far off, oil alone, the same without
	// it, nothing at all, a crowd elsewhere. Each is what a new Window draws; and three hands draw what one does.
	{
		Window Used(512);
		int Pictures = 0, Left = 0, Parted = 0, Lost = 0;
		for (int K = 0; K < 24; ++K)
		{
			Scene Of;
			Of.Now = 300.0 + 7.0 * K;
			const int Kind = K % 6;
			const double X = 400.0 * std::cos(1.7 * K), Y = 400.0 * std::sin(1.7 * K), Size = K % 4 == 3 ? 3400.0 : 280.0 + 90.0 * (K % 5);
			if (Kind != 2 && Kind != 4)
			{
				for (int S = 0; S < (Kind == 1 ? 1 : 5); ++S)
				{
					Of.Ships.push_back(Weaving(S, X + (Kind == 1 ? 0.45 * Size : 70.0 * S) - 900.0, Y + 60.0 * S, Of.Now, 11.0 + S, 0.4, 85.0));
				}
			}
			if (Kind == 0 || Kind == 2)
			{
				Band(Of.Oil, X + 0.1 * Size, Y, 0.7 * Size, 14.0, 0.8 * K, 0.7f);
			}
			if (Kind == 5)
			{
				Track Run;
				Run.HeadX = X;
				Run.HeadY = Y;
				Run.Run = 140.0;
				Of.Tracks.push_back(Run);
				Patch Slick;
				Slick.X = X - 60.0;
				Slick.Y = Y + 40.0;
				UnderFlames(Slick, 20.0, 3.0, -2.0, 11.0, 1.0);
				Of.Patches.push_back(Slick);
			}
			for (int S = 0; S < (Kind == 1 || Kind == 4 ? 0 : 5); ++S)
			{
				// (shells that fell round there in the last minute, one of them half over the picture's edge)
				Of.Scars.push_back({ X + (S == 4 ? 0.5 * Size : 45.0 * S - 80.0), Y - 30.0 * S, Of.Now - 2.0 - 11.0 * S, 9.0 + 6.0 * S, 4.0 + S, 8.0 + 2.0 * S, S == 3, K + S });
			}
			if (Kind != 1 && Kind != 4)
			{
				// (and the sea closing over two ships going down, the second half over the picture's edge)
				for (const double Off : { 0.1, 0.5 })
				{
					Closing Over;
					Over.X = X + Off * Size;
					Over.Y = Y - 0.3 * Off * Size;
					Over.WayX = 0.6;
					Over.WayY = 0.8;
					Over.Cell = 1.3;
					Over.Down = 150;
					Over.Over = 40;
					for (int R = 0; R < Over.Down; ++R)
					{
						for (int C = 0; C < Over.Over; ++C)
						{
							const bool bEdge = R == 0 || C == 0 || R + 1 == Over.Down || C + 1 == Over.Over;
							const float Has = bEdge ? 0.0f : static_cast<float>(((R * 37 + C * 101 + K) % 97) / 97.0);
							Over.Fresh.push_back(Has * Has);
							Over.Old.push_back(0.7f * Has);
							Over.Up.push_back(1.5f * Has * Has);
						}
					}
					Of.Closings.push_back(Over);
				}
			}
			Used.Draw(Of, X, Y, Size);
			Window New(512), Shared(512);
			New.Draw(Of, X, Y, Size);
			Shared.Begin(X, Y, Size);
			Window::Strip Hands[3];
			const int Ends[4] = { 0, 131, 340, 512 };
			for (int H = 0; H < 3; ++H)
			{
				Shared.Lay(Of, Ends[H], Ends[H + 1], Hands[H]);
			}
			Shared.Finish(Hands, 3);
			++Pictures;
			Left += Same(Used, New) ? 0 : 1;
			Parted += Same(Shared, New) ? 0 : 1;
			Lost += Holds(New) ? 0 : 1;
		}
		Checks += 3;
		Failed += (Left == 0 ? 0 : 1) + (Parted == 0 ? 0 : 1) + (Lost == 0 ? 0 : 1);
		std::printf("  %s  one picture after another: %d of %d hold something of the last one\n", Left == 0 ? "ok  " : "FAIL", Left, Pictures);
		std::printf("  %s  three hands at one picture: %d of %d are not what one hand draws\n", Parted == 0 ? "ok  " : "FAIL", Parted, Pictures);
		std::printf("  %s  the smaller copies: %d of %d pictures hold more or less than their copies, or anything outside their own part\n", Lost == 0 ? "ok  " : "FAIL", Lost, Pictures);
	}

	// The edge of a long wake, seen from above: where the calm of her screws' water ends, from one point of the picture to the
	// next along her path. It strays, and never jumps (it went in steps, when each piece of her path had an edge of its own).
	for (const double Size : { 420.0, 1200.0, 4200.0 })
	{
		const int Side = Size > 1500.0 ? 1024 : 512;
		Scene Of;
		Of.Now = 700.0;
		Of.Ships.push_back(Straight(3, 0.46 * Size, 0.0, Of.Now, 150.0, 14.0));
		Window In(Side);
		In.Draw(Of, 0.0, 0.0, Size);
		const double Cell = Size / Side;
		double Before = -1.0, Jump = 0.0, Least = 1e9, Most = 0.0;
		for (int X = 4; X < static_cast<int>((0.46 * Size - 260.0) / Cell + 0.5 * Side); ++X)
		{
			// (from her middle line out to where it is half as calm as at its calmest)
			auto Calm = [&](int Y) { return static_cast<double>(In.Marks()[(static_cast<size_t>(Y) * static_cast<size_t>(Side) + static_cast<size_t>(X)) * 4 + 2]); };
			const double Half = 0.5 * Calm(Side / 2);
			int Y = Side / 2;
			while (Y + 1 < Side && Calm(Y + 1) > Half)
			{
				++Y;
			}
			const double Edge = (Y + (Calm(Y) - Half) / std::max(Calm(Y) - Calm(Y + 1), 1.0) - 0.5 * Side + 0.5) * Cell;
			if (Before >= 0.0)
			{
				Jump = std::max(Jump, std::fabs(Edge - Before) / Cell);
			}
			Before = Edge;
			Least = std::min(Least, Edge);
			Most = std::max(Most, Edge);
		}
		const bool bGood = Jump < 0.75 && Most - Least > 2.0 && Most < 12.0 + 1.1 * std::sqrt(Size);
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  the edge of a long wake, a window of %.0f m: %.1f to %.1f m from her path, at the most %.2f m aside for a metre along\n", bGood ? "ok  " : "FAIL", Size, Least, Most, Jump);
	}

	// The foam a shell leaves: there from when it strikes, gone when its time is up, growing and going without a jump; a torn sheet
	// with the water in it and none cut out of paper; within its reach; and as much of it in a broad picture as in a near one.
	for (const Scar& Fell : { Scar{ 3.0, -5.0, 100.0, 30.0, 9.5, 17.0, false, 5 }, Scar{ 3.0, -5.0, 100.0, 15.0, 6.3, 13.0, false, 2 }, Scar{ 3.0, -5.0, 100.0, 9.0, 3.9, 7.6, false, 3 }, Scar{ 3.0, -5.0, 100.0, 12.0, 6.0, 9.0, true, 8 } })
	{
		const double Size = 12.0 * Fell.Reach, Broads = 3000.0;
		Window In(256), Was(256), Broad(1024);
		Scene Of;
		Of.Scars.push_back(Fell);
		double Jump = 0.0, Sheet = 0.0, Out = 0.0, Most = 0.0, MostAt = 0.0, Apart = 0.0;
		bool bEmpty = true, bHere = true;
		auto White = [](const Window& From, size_t At) { return std::max(From.Marks()[At] / 255.0, From.Marks()[At + 1] / 255.0); };
		auto All = [&White](const Window& From, double Across)
		{
			double Sum = 0.0;
			for (size_t At = 0; At < static_cast<size_t>(From.Side()) * static_cast<size_t>(From.Side()) * 4; At += 4) { Sum += White(From, At); }
			return Sum * Across * Across / (static_cast<double>(From.Side()) * From.Side());
		};
		for (const double T : { Fell.T - 0.1, Fell.Ends() + 0.01 })
		{
			Of.Now = T;
			In.Draw(Of, 0.0, 0.0, Size);
			bEmpty = bEmpty && !In.Any();
		}
		bool bHas = false;
		for (double T = Fell.T + 0.05; T < Fell.Ends(); T += T < Fell.T + Fell.Down ? 0.1 : 0.4)
		{
			Of.Now = T;
			In.Draw(Of, 0.0, 0.0, Size);
			bHere = bHere && (In.Any() || T > Fell.Ends() - 1.0);
			const double Step = Size / 256.0;
			double Solid = 0.0, Lies = 0.0, Change = 0.0;
			for (int K = 0; K < 256 * 256; ++K)
			{
				const size_t At = 4 * static_cast<size_t>(K);
				const double Much = White(In, At), Off = std::hypot((K % 256 - 127.5) * Step - Fell.X, (K / 256 - 127.5) * Step - Fell.Y);
				Out = Much > 0.0 ? std::max(Out, Off / Fell.Reach) : Out;
				Lies += Much > 0.2 ? 1.0 : 0.0;
				// (from there on the ink draws a sheet without a hole: FleetSeaInk.inl's White)
				Solid += In.Marks()[At] > 0.80 * 255.0 || In.Marks()[At + 1] > 0.71 * 255.0 ? 1.0 : 0.0;
				Change = bHas ? std::max(Change, std::fabs(Much - White(Was, At))) : 0.0;
			}
			Jump = std::max(Jump, T > Fell.T + 0.5 ? Change : 0.0);
			Sheet = Lies > 200.0 ? std::max(Sheet, Solid / Lies) : Sheet;
			const double Foam = All(In, Size);
			if (Foam > Most) { Most = Foam; MostAt = T - Fell.T; }
			std::swap(In, Was);
			bHas = true;
		}
		for (const double After : { 1.0, 0.8 * Fell.Down, Fell.Down + 1.5 * Fell.Lasts })
		{
			Of.Now = Fell.T + After;
			In.Draw(Of, 0.0, 0.0, Size);
			Broad.Draw(Of, 0.0, 0.0, Broads);
			Apart = std::max(Apart, std::fabs(All(Broad, Broads) / All(In, Size) - 1.0));
		}
		const bool bGood = bEmpty && bHere && Jump < 1.1 / Fell.Down && Sheet < 0.5 && Out > 0.9 && Out < 1.7 && MostAt > 0.6 * Fell.Down && MostAt < Fell.Down + Fell.Lasts && Apart < 0.25;
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  the foam %s of %.0f m leaves: %s before and after its time, %s during it; most of it after %.1f s; at the most %.2f more or less from one picture to the next, %.0f %% of it a sheet without a hole, out to %.2f of its reach, %.0f %% more or less of it in a broad picture\n",
			bGood ? "ok  " : "FAIL", Fell.bBoil ? "a boil" : "a column", Fell.Reach, bEmpty ? "none" : "SOME", bHere ? "there" : "MISSING", MostAt, Jump, 100.0 * Sheet, Out, 100.0 * Apart);
	}

	// Her bow wave, from beside her: foam runs down its outer side (bare, all that was seen of it from low down was a chalk line
	// along her dark side), and from a tenth of her length on it is torn, not a sheet without a hole.
	for (const std::pair<double, double>& Made : { std::pair<double, double>{ 110.0, 14.0 }, { 110.0, 10.0 }, { 180.0, 13.0 }, { 230.0, 12.0 } })
	{
		const double Long = Made.first, Speed = Made.second, Size = 1.3 * Long;
		const int Side = 1024;
		Scene Of;
		Of.Now = 700.0;
		Of.Ships.push_back(Straight(3, 0.0, 0.0, Of.Now, Long, Speed));
		Window In(Side);
		const double Stem = 0.5 * Long - StemAft(Of.Ships[0]), Mid = Stem - 0.3 * Long, Step = Size / Side;
		In.Draw(Of, Mid, 0.0, Size);
		auto At = [&](double X, double Y) { return 4 * (static_cast<size_t>((Y / Size + 0.5) * Side) * Side + static_cast<size_t>(((X - Mid) / Size + 0.5) * Side)); };
		double Lines = 0.0, Bare = 0.0, White = 0.0, Solid = 0.0;
		for (double Aft = 0.03 * Long; Aft < 0.40 * Long; Aft += Step)
		{
			for (const double Hand : { -1.0, 1.0 })
			{
				const double X = Stem - Aft, Lies = BowCrest(Long, 0.1 * Long, Aft);
				double Top = 0.0, Crest = Lies;
				for (double Y = Lies - 3.0; Y < Lies + 3.0; Y += Step)
				{
					const double Up = In.UpAt(X, Hand * Y);
					if (Up > Top) { Top = Up; Crest = Y; }
				}
				double Foam = 0.0, Many = 0.0;
				for (double Y = Crest; Y < Crest + 12.0 && In.UpAt(X, Hand * Y) > 0.25 * Top; Y += Step)
				{
					if (In.UpAt(X, Hand * Y) > 0.70 * Top)
					{
						continue; // (the crest itself)
					}
					const size_t K = At(X, Hand * Y);
					Foam += std::max(In.Marks()[K], In.Marks()[K + 1]) / 255.0;
					Many += 1.0;
				}
				if (Aft < 0.22 * Long)
				{
					Lines += 1.0;
					Bare += Foam <= 0.20 * Many ? 1.0 : 0.0;
				}
				for (double Y = HullHalf(Long, 0.1 * Long, Aft) + 1.0; Aft > 0.1 * Long && Y < Crest + 6.0; Y += Step)
				{
					const size_t K = At(X, Hand * Y);
					White += std::max(In.Marks()[K], In.Marks()[K + 1]) > 51 ? 1.0 : 0.0;
					Solid += In.Marks()[K] > 0.80 * 255.0 || In.Marks()[K + 1] > 0.71 * 255.0 ? 1.0 : 0.0;
				}
			}
		}
		const bool bGood = Bare < 0.20 * Lines && Solid < 0.35 * White && White > 0.0;
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  the bow wave of a ship of %.0f m at %.0f m/s: its outer side bare along %.0f %% of it, %.0f %% of its white a sheet without a hole\n", bGood ? "ok  " : "FAIL", Long, Speed, 100.0 * Bare / std::max(Lines, 1.0), 100.0 * Solid / std::max(White, 1.0));
	}

	// Oil: as much of it as was laid, no more and no less where its triangles meet, and a trail finer than a point of the broad
	// window is a thinner line there and not a row of dots.
	for (const double Size : { 300.0, 2600.0, 14000.0 })
	{
		const int Side = Size > 1000.0 ? 1024 : 512;
		double Worst = 0.0, Rough = 0.0, Gaps = 0.0;
		for (int K = 0; K < 12; ++K)
		{
			const double Turn = 0.29 * K, Long = 0.6 * Size, Wide = Size > 5000.0 ? 9.0 : 0.045 * Size, Cell = Size / Side;
			Scene Of;
			Band(Of.Oil, 0.013 * Size, -0.02 * Size, Long, Wide, Turn, 0.8f);
			Window In(Side);
			In.Draw(Of, 0.0, 0.0, Size);
			double Sum = 0.0;
			for (size_t At = 3; At < static_cast<size_t>(Side) * static_cast<size_t>(Side) * 4; At += 4)
			{
				Sum += In.Marks()[At] / 255.0;
			}
			Worst = std::max(Worst, std::fabs(Sum * Cell * Cell / (Long * Wide * 0.8) - 1.0));
			// (across it at each point's breadth along it: what lies there, and how much that varies)
			double Low = 1e9, High = 0.0;
			for (double A = -0.45 * Long; A < 0.45 * Long; A += 4.0 * Cell)
			{
				double Here = 0.0;
				for (int S = 0; S < 8; ++S)
				{
					for (double B = -0.5 * Wide - 2.0 * Cell; B <= 0.5 * Wide + 2.0 * Cell; B += 0.25 * Cell)
					{
						const double L = A + 0.5 * S * Cell, X = 0.013 * Size + L * std::cos(Turn) - B * std::sin(Turn), Y = -0.02 * Size + L * std::sin(Turn) + B * std::cos(Turn);
						const int Ix = static_cast<int>(X / Cell + 0.5 * Side), Iy = static_cast<int>(Y / Cell + 0.5 * Side);
						Here += In.Marks()[(static_cast<size_t>(Iy) * static_cast<size_t>(Side) + static_cast<size_t>(Ix)) * 4 + 3];
						if (std::fabs(B) < 0.5 * Wide - 1.5 * Cell)
						{
							Rough = std::max(Rough, std::fabs(In.Marks()[(static_cast<size_t>(Iy) * static_cast<size_t>(Side) + static_cast<size_t>(Ix)) * 4 + 3] / 255.0 - 0.8));
						}
					}
				}
				Low = std::min(Low, Here);
				High = std::max(High, Here);
			}
			Gaps = std::max(Gaps, 1.0 - Low / std::max(High, 1e-9));
		}
		// (in the broadest window it is only two or three of the grid's places wide, and how many depends on how it lies)
		const bool bGood = Worst < (Size > 5000.0 ? 0.30 : 0.03) && Rough < 0.01 && Gaps < 0.45;
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  a band of oil in a window of %.0f m: %.1f %% more or less than was laid, %.3f off within it, at its thinnest %.0f %% less than at its thickest\n", bGood ? "ok  " : "FAIL", Size, 100.0 * Worst, Rough, 100.0 * Gaps);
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
	// The waves run the way the wind blows, as tall as they were; and where the water is pressed together in one place it is drawn apart
	// in another, by just as much at any moment (which holds only while the pushes and the heights are kept apart in the sums).
	for (const double Wind : { 5.0, 9.0, 15.0 })
	{
		FleetSwell::Weather Told;
		Told.Wind = Wind;
		Told.Toward = 0.7;
		Told.Seed = 11;
		FleetSwell::Field Sea;
		Sea.Begin(Told);
		double Least = 9.0, Most = 0.0, Off = 0.0, With = 1.0, Against = -1.0;
		for (const double T : { 0.0, 2.7, 61.3, 480.0 })
		{
			double Tall = 0.0;
			for (int B = 0; B < FleetSwell::Bands; ++B)
			{
				FleetSwell::Sheet Now;
				Sea.Make(B, T, nullptr, Now);
				double Mean = 0.0, Up = 0.0;
				for (size_t I = 0; I < Now.Up.size(); ++I)
				{
					Mean += static_cast<double>(Now.Squeeze[I]);
					Up += static_cast<double>(Now.Up[I]) * static_cast<double>(Now.Up[I]);
				}
				Off = std::max(Off, std::fabs(Mean / static_cast<double>(Now.Up.size()) - 1.0));
				Tall += Up / static_cast<double>(Now.Up.size());
				if (B == 0)
				{
					FleetSwell::Sheet Next;
					Sea.Make(B, T + 0.5, nullptr, Next);
					const double Cell = Sea.Length(B) / FleetSwell::N, Runs = 0.5 * 0.9 * Wind, Way = Told.Toward - FleetSwell::Field::Lies(B);
					With = std::min(With, Alike(Now, Next, Cell, Way, Runs));
					Against = std::max(Against, Alike(Now, Next, Cell, Way, -Runs));
				}
			}
			Least = std::min(Least, 4.0 * std::sqrt(Tall));
			Most = std::max(Most, 4.0 * std::sqrt(Tall));
		}
		const bool bGood = Off < 0.002 && With > 0.85 && With > Against + 0.1 && Most < 1.25 * Least;
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  the waves run, wind %.0f m/s: half a second on they are %.2f like themselves pushed downwind, %.2f upwind; %.2f to %.2f m tall; the squeezes off by %.4f on the mean\n", bGood ? "ok  " : "FAIL", Wind, With, Against, Least, Most, Off);
	}
	// The ships that the water mirrors: a line of seven seen from an eye that flies along it. The four that look the largest are
	// drawn, and none comes, goes or changes its place in the picture at a blow.
	{
		std::vector<FleetSea::Hull> Line;
		for (int K = 0; K < 7; ++K)
		{
			const double Long = K % 3 == 0 ? 260.0 : 115.0;
			Line.push_back({ 400.0 * K, 30.0 * K, 1.0, 0.0, Long, 0.1 * Long, FleetSea::StandsOf(Long) });
		}
		double Jump = 0.0, Lowest = 1.0e9;
		bool bLargest = true;
		std::vector<double> Before;
		for (double X = -600.0; X < 3000.0; X += 2.0)
		{
			FleetSea::Numbers Out;
			const double EyeY = -350.0;
			FleetSea::NumbersHulls(Line.data(), static_cast<int>(Line.size()), X, EyeY, Out);
			std::vector<double> Now(Line.size(), 0.0);
			for (int K = 0; K < FleetSea::MostHulls; ++K)
			{
				const float* Ship = Out.V[static_cast<int>(FleetSea::Number::Ship0) + K];
				for (size_t I = 0; I < Line.size(); ++I)
				{
					if (std::fabs(Line[I].X - X - static_cast<double>(Ship[0])) < 0.01 && std::fabs(Line[I].Y - EyeY - static_cast<double>(Ship[1])) < 0.01) { Now[I] = static_cast<double>(Out[FleetSea::Number::Tops][K]) / Line[I].High; }
				}
			}
			for (size_t I = 0; I < Line.size() && !Before.empty(); ++I) { Jump = std::max(Jump, std::fabs(Now[I] - Before[I])); }
			// (the nearest of them is always there whole)
			size_t Near = 0;
			for (size_t I = 1; I < Line.size(); ++I) { Near = std::hypot(Line[I].X - X, Line[I].Y - EyeY) < std::hypot(Line[Near].X - X, Line[Near].Y - EyeY) ? I : Near; }
			bLargest = bLargest && Now[Near] > 0.0;
			Lowest = std::min(Lowest, Now[Near]);
			Before = Now;
		}
		FleetSea::Numbers None;
		FleetSea::NumbersHulls(nullptr, 0, 0.0, 0.0, None);
		const bool bNone = None[FleetSea::Number::Tops][0] <= 0.0f && None[FleetSea::Number::Tops][3] <= 0.0f;
		const bool bGood = Jump < 0.12 && bLargest && Lowest > 0.99 && bNone;
		++Checks;
		Failed += bGood ? 0 : 1;
		std::printf("  %s  the ships in the water's mirror: flying past seven of them, none grows or sinks by more than %.3f of herself in two metres, the nearest never under %.2f\n", bGood ? "ok  " : "FAIL", Jump, Lowest);
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
