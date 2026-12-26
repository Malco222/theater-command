#include "Battle/FleetSeaCore.h"

#include <algorithm>
#include <cmath>

namespace FleetSea
{
	const char* NameOf(Number Which)
	{
		static const char* const Names[NumberCount] = { "Fan0", "Fan1", "Turn0", "Turn1", "Per0", "Per1", "Cells", "Foam", "Slope", "Wind", "Sky", "High", "Deep", "Haze", "Sun",
			"Win0", "Win1", "Lift", "Kept", "Fire0", "Fire1", "Fire2", "Fire3", "Fires", "Deeps", "Foot", "Lain", "Ship0", "Ship1", "Ship2", "Ship3", "Beams", "Tops" };
		return Names[static_cast<int>(Which)];
	}

	namespace
	{
		void Put(float* To, double A, double B, double C, double D)
		{
			To[0] = static_cast<float>(A);
			To[1] = static_cast<float>(B);
			To[2] = static_cast<float>(C);
			To[3] = static_cast<float>(D);
		}
		// The haze lies low on the sea: half as thick as at the water some sixty metres up, next to none above three hundred.
		// So an eye near the water looks at the horizon through all of it, and one high up through a little of it, slantwise,
		// and sees the sea dark (the Mac's first pictures from 1,300 m, 24 December, had it pale grey from edge to edge: the
		// haze was reckoned by distance alone). What air there is beyond that is the engine's own haze, from 15 km on.
		constexpr double HazeDeep = 85.0, HazeWay = 8600.0;
		// (the share of a way's haze that is left when it runs from the water up to an eye that high)
		double HazeLeft(double EyeUp)
		{
			const double Up = std::max(EyeUp, 1.0) / HazeDeep;
			return (1.0 - std::exp(-Up)) / Up;
		}
		double Turned(double At, double Length)
		{
			const double T = At / Length;
			return T - std::floor(T);
		}
	}

	void WindowsFor(double EyeX, double EyeY, double EyeUp, double Facing, double Pitch, double HalfWide, double Subject, Window (&Out)[2])
	{
		const double Up = std::max(EyeUp, 1.0);
		double Off = Subject;
		if (Off <= 0.0)
		{
			Off = Pitch < -0.02 ? Up / std::tan(-Pitch) : Up / 0.02;
		}
		Off = std::clamp(Off, 0.0, 9000.0);
		// (as wide as the picture is there, with half as much again to each side for what is nearer and further; steps of a
		// quarter, so that the size holds still while the eye glides)
		const double Seen = 2.0 * std::tan(std::min(HalfWide, 1.2)) * std::hypot(Off, Up);
		const double Asked = std::clamp(1.5 * Seen, 140.0, 5000.0);
		const double Size = 140.0 * std::pow(1.25, std::ceil(std::log(Asked / 140.0) / std::log(1.25) - 1e-6));
		Out[0].Side = 512;
		Out[0].Size = Size;
		Out[0].X = EyeX + std::cos(Facing) * Off;
		Out[0].Y = EyeY + std::sin(Facing) * Off;
		Out[1].Side = 1024;
		Out[1].Size = std::clamp(12.0 * Size, 3500.0, 16000.0);
		// (the broad one reaches ahead of the eye, not behind it)
		const double Ahead = std::max(Off, 0.36 * Out[1].Size);
		Out[1].X = EyeX + std::cos(Facing) * Ahead;
		Out[1].Y = EyeY + std::sin(Facing) * Ahead;
	}

	void NumbersOf(const FleetSwell::Field& Sea, const Light& By, int Rows, int Columns, Numbers& Out)
	{
		using FleetSwell::N;
		const FleetSwell::Weather& W = Sea.Told();
		Out[Number::Fan1][1] = static_cast<float>(Rows);
		Out[Number::Fan1][2] = static_cast<float>(Columns);
		for (int K = 0; K < 2; ++K)
		{
			const double La = Sea.Lies(2 * K), Lb = Sea.Lies(2 * K + 1), Oa = 1.0 / Sea.Length(2 * K), Ob = 1.0 / Sea.Length(2 * K + 1);
			Put(Out[K == 0 ? Number::Per0 : Number::Per1], std::cos(La) * Oa, std::sin(La) * Oa, std::cos(Lb) * Ob, std::sin(Lb) * Ob);
		}
		Put(Out[Number::Cells], Sea.Length(0) / N, Sea.Length(1) / N, Sea.Length(2) / N, Sea.Length(3) / N);
		// (the wind's streaks come in from Beaufort 4 on; the lace's picture is 17 m across)
		const double Streaks = std::clamp((W.Wind - 6.0) / 8.0, 0.0, 1.0);
		Put(Out[Number::Foam], Sea.FoamFrom(), Sea.FoamWhole(), 0.55 * Streaks, 1.0 / 17.0);
		// (the slopes the bands hold, shared evenly over the wave lengths, and the finest ripples', which none holds: Cox and
		// Munk's whole, less what the bands have)
		const double Held = Sea.SlopeSquare(), All = 0.003 + 0.00512 * W.Wind;
		const double Folds = Held / std::max(Sea.SlopeRate(), 1e-9);
		Put(Out[Number::Slope], Sea.SlopeRate(), Sea.Shortest(3), Folds, std::max(All - Held, 0.006));
		Put(Out[Number::Wind], std::cos(W.Toward), std::sin(W.Toward), 1.0 / 190.0, 1.0 / 1130.0);
		Put(Out[Number::Sky], By.SkyLow[0], By.SkyLow[1], By.SkyLow[2], 1.0 / By.SkyFalls);
		Put(Out[Number::High], By.SkyLow[0] * By.SkyHigh[0], By.SkyLow[1] * By.SkyHigh[1], By.SkyLow[2] * By.SkyHigh[2], By.Reflect);
		Put(Out[Number::Deep], 0.0060, 0.0190, 0.0255, 1.0);
		Put(Out[Number::Haze], 0.94, 1.0 / HazeWay, 1.15, Sea.FoamMean() - 1.0); // (the second by the eye's height each frame: NumbersNow)
		Put(Out[Number::Sun], std::cos(By.SunUp) * std::cos(By.SunFrom), std::cos(By.SunUp) * std::sin(By.SunFrom), std::sin(By.SunUp), By.SunShare);
		// (a crest is thin from half a significant height up. The squeeze keeps half its spread when a point covers some twelve
		// of them, measured over winds of 4 to 17 m/s)
		Put(Out[Number::Lift], 1.0 / std::max(0.9 * Sea.Significant(), 0.3), 0.0, 0.0, 1.0 / std::max(18.0 * Sea.Significant(), 1.0));
		Put(Out[Number::Kept], Sea.KeptFrom(), Sea.KeptWhole(), Sea.KeptMean() - 1.0, 0.45);
	}

	void NumbersNow(const FleetSwell::Field& Sea, const FleetSwell::Fan& Laid, double EyeX, double EyeY, double EyeUp, const Window (&Wins)[2], Numbers& Out)
	{
		Put(Out[Number::Fan0], Laid.Left, Laid.Span, Laid.Near, Laid.Scale);
		const double Ahead = Laid.Left + 0.5 * Laid.Span;
		Put(Out[Number::Foot], -std::cos(Ahead) * Laid.Back, -std::sin(Ahead) * Laid.Back, 0.0, 0.0);
		float* const F = Out[Number::Fan1];
		F[0] = static_cast<float>(Laid.Grow);
		F[3] = static_cast<float>(EyeUp);
		Out[Number::Haze][1] = static_cast<float>(HazeLeft(EyeUp) / HazeWay);
		for (int K = 0; K < 2; ++K)
		{
			double T[4];
			for (int J = 0; J < 2; ++J)
			{
				const int B = 2 * K + J;
				const double C = std::cos(Sea.Lies(B)), S = std::sin(Sea.Lies(B));
				T[2 * J] = Turned(EyeX * C + EyeY * S, Sea.Length(B));
				T[2 * J + 1] = Turned(EyeY * C - EyeX * S, Sea.Length(B));
			}
			Put(Out[K == 0 ? Number::Turn0 : Number::Turn1], T[0], T[1], T[2], T[3]);
		}
		for (int K = 0; K < 2; ++K)
		{
			const Window& W = Wins[K];
			Put(Out[K == 0 ? Number::Win0 : Number::Win1], W.X - EyeX, W.Y - EyeY, 1.0 / std::max(W.Size, 1.0), W.bOn ? 1.0 : 0.0);
			Out[Number::Lift][1 + K] = static_cast<float>(std::max(W.Size, 1.0) / std::max(W.Side, 1));
		}
	}

	void NumbersLain(double East, double North, double Drift, Numbers& Out)
	{
		Put(Out[Number::Lain], East, North, Drift, 0.0);
	}

	void NumbersFire(int K, const Fire& One, double EyeX, double EyeY, Numbers& Out)
	{
		const bool bLit = One.Bright > 0.0 && One.High > 0.0;
		Put(Out.V[static_cast<int>(Number::Fire0) + K], One.X - EyeX, One.Y - EyeY, One.High, bLit ? One.Bright : 0.0);
		// (the oval as the eye sees it: half its breadth across the way to it, and half its depth along it. The flames at its
		// edge are some metres broad themselves)
		const double Dx = One.X - EyeX, Dy = One.Y - EyeY, Off = std::max(std::hypot(Dx, Dy), 0.01), Ux = Dx / Off, Uy = Dy / Off, Edge = 0.35 * std::max(One.High, 0.0);
		Out[Number::Fires][K] = static_cast<float>(std::hypot(One.Ay * Ux - One.Ax * Uy, One.By * Ux - One.Bx * Uy) + Edge + 0.5);
		Out[Number::Deeps][K] = static_cast<float>(std::hypot(One.Ax * Ux + One.Ay * Uy, One.Bx * Ux + One.By * Uy) + Edge + 0.5);
	}

	double StandsOf(double Long)
	{
		return std::clamp(0.115 * Long, 3.0, 32.0);
	}

	void NumbersHulls(const Hull* Given, int Many, double EyeX, double EyeY, Numbers& Out)
	{
		// (how large she looks: her height over how far her nearest end is. One more than are drawn is ranked, to let go by)
		int Which[MostHulls + 1];
		double Looks[MostHulls + 1];
		int Kept = 0;
		for (int K = 0; K < Many; ++K)
		{
			const Hull& One = Given[K];
			if (One.High <= 0.05 || One.Long <= 1.0 || One.Beam <= 0.2)
			{
				continue;
			}
			const double Large = One.High / (std::max(std::hypot(One.X - EyeX, One.Y - EyeY) - 0.5 * One.Long, 0.0) + 40.0);
			int At = std::min(Kept, MostHulls);
			if (Kept > MostHulls && Large <= Looks[MostHulls])
			{
				continue;
			}
			for (; At > 0 && Large > Looks[At - 1]; --At)
			{
				Looks[At] = Looks[At - 1];
				Which[At] = Which[At - 1];
			}
			Looks[At] = Large;
			Which[At] = K;
			Kept = std::min(Kept + 1, MostHulls + 1);
		}
		const double Next = Kept > MostHulls ? Looks[MostHulls] : 0.0;
		for (int K = 0; K < MostHulls; ++K)
		{
			const Hull One = K < Kept ? Given[Which[K]] : Hull();
			const double Half = 0.5 * One.Long, Whole = K < Kept ? std::clamp((Looks[K] / std::max(Next, 1e-6) - 1.0) / 0.25, 0.0, 1.0) : 0.0;
			Put(Out.V[static_cast<int>(Number::Ship0) + K], One.X - EyeX, One.Y - EyeY, One.AheadX * Half, One.AheadY * Half);
			Out[Number::Beams][K] = static_cast<float>(0.5 * One.Beam);
			Out[Number::Tops][K] = static_cast<float>(One.High * Whole);
		}
	}
}
