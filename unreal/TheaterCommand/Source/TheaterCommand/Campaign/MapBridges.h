#pragma once

#include <algorithm>
#include <cmath>

/**
 * (Release 2, tc.Map.TrueRivers; the Mac's pictures of 24 December 2026: bridges on dry land beside the river, and tracks
 * that crossed the water without one.) WHERE A TRACK RUNS OVER WATER, plain numbers without Unreal
 * (Tools/true_land checks them). A river is drawn as short lengths, each so broad at its two ends; the water of one length
 * is all that lies nearer to it than that.
 */
namespace TheaterMapBridges
{
	/** From where to where along a way something lies, in map units from the way's beginning; none where From > To. */
	struct FRun
	{
		double From = 1.0e9, To = -1.0e9;
		bool Any() const { return From <= To; }
		void Take(double A, double B) { From = std::min(From, A); To = std::max(To, B); }
	};

	/** The run of the way from (AX, AY) to (BX, BY) that lies over the water of the length from (PX, PY) to (QX, QY), Half broad to either side. */
	inline FRun OverWater(double AX, double AY, double BX, double BY, double PX, double PY, double QX, double QY, double Half)
	{
		FRun Out;
		const double Long = std::hypot(BX - AX, BY - AY), Length = std::hypot(QX - PX, QY - PY);
		if (Long < 1.0e-6)
		{
			return Out;
		}
		const double DX = (BX - AX) / Long, DY = (BY - AY) / Long;
		// (the round ends of the length)
		for (int End = 0; End < 2; ++End)
		{
			const double X = (End == 0 ? PX : QX) - AX, Y = (End == 0 ? PY : QY) - AY;
			const double On = X * DX + Y * DY, Off = X * DY - Y * DX;
			if (std::fabs(Off) < Half)
			{
				const double Reach = std::sqrt(Half * Half - Off * Off);
				Out.Take(On - Reach, On + Reach);
			}
		}
		// (and the straight water between them: a strip Half to either side, as long as the length)
		if (Length > 1.0e-6)
		{
			const double LX = (QX - PX) / Length, LY = (QY - PY) / Length;
			double From = -1.0e9, To = 1.0e9;
			auto Within = [&From, &To](double Start, double Slope, double Low, double High)
			{
				if (std::fabs(Slope) < 1.0e-9)
				{
					if (Start < Low || Start > High) { To = From - 1.0; }
					return;
				}
				const double T0 = (Low - Start) / Slope, T1 = (High - Start) / Slope;
				From = std::max(From, std::min(T0, T1));
				To = std::min(To, std::max(T0, T1));
			};
			Within((AX - PX) * LX + (AY - PY) * LY, DX * LX + DY * LY, 0.0, Length);
			Within((AX - PX) * LY - (AY - PY) * LX, DX * LY - DY * LX, -Half, Half);
			if (From <= To)
			{
				Out.Take(From, To);
			}
		}
		Out.From = std::max(Out.From, 0.0);
		Out.To = std::min(Out.To, Long);
		return Out;
	}

	/** How near two stretches come to each other: nothing where they cross. */
	inline double Apart(double AX, double AY, double BX, double BY, double CX, double CY, double DX, double DY)
	{
		auto Turn = [](double PX, double PY, double QX, double QY, double RX, double RY) { return (QX - PX) * (RY - PY) - (QY - PY) * (RX - PX); };
		if (Turn(AX, AY, BX, BY, CX, CY) * Turn(AX, AY, BX, BY, DX, DY) < 0.0 && Turn(CX, CY, DX, DY, AX, AY) * Turn(CX, CY, DX, DY, BX, BY) < 0.0)
		{
			return 0.0;
		}
		auto Off = [](double X, double Y, double PX, double PY, double QX, double QY)
		{
			const double Long = (QX - PX) * (QX - PX) + (QY - PY) * (QY - PY);
			const double T = Long > 1.0e-12 ? std::min(std::max(((X - PX) * (QX - PX) + (Y - PY) * (QY - PY)) / Long, 0.0), 1.0) : 0.0;
			return std::hypot(X - PX - T * (QX - PX), Y - PY - T * (QY - PY));
		};
		return std::min(std::min(Off(AX, AY, CX, CY, DX, DY), Off(BX, BY, CX, CY, DX, DY)), std::min(Off(CX, CY, AX, AY, BX, BY), Off(DX, DY, AX, AY, BX, BY)));
	}
}
