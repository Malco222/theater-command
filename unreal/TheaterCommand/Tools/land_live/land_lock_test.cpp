// LOCK ON over a unit on the move (Battle/LandGeneralEye, Settings::bUnitLead): the general's view flown over a made-up
// field with a column of tanks crossing it, the clock at x1, x2 and x4, one of them knocked out on the way, the clock
// held and let go. With the lead the view rides over the unit; without it (the row freeview off) it trails, as before.
// And with infantry coming on behind the tanks: held where the player's screen has the unit (SetPlaces), the view is on
// the tanks' own frame, not on the grass between them and the men.
// Tools/land_live/lock.sh runs it: seconds.

#include "Battle/LandGeneralEye.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace
{
	int Failures = 0;

	void Check(bool bRight, const char* What, double Is)
	{
		std::printf("%s %s: %.2f\n", bRight ? "ok  " : "FAIL", What, Is);
		if (!bRight) ++Failures;
	}

	/** Five tanks in column at 10 m a battle second for a minute, then halted; the last knocked out at 30 s. */
	LandFeed::Recording Field()
	{
		LandFeed::Recording Rec;
		Rec.Ground.W = 3000.0;
		Rec.Ground.H = 2000.0;
		Rec.End = Rec.Limit = 400.0;
		for (int K = 0; K < 5; ++K)
		{
			LandFeed::Track Tr;
			Tr.Block = 7;
			Tr.K = K;
			Tr.Role = "tank";
			for (int T = 0; T <= 200; ++T)
			{
				LandFeed::Point P;
				P.T = T;
				P.X = 600.0 - 30.0 * K + 10.0 * std::min(T, 60);
				P.Y = 800.0;
				P.F = 1.5707963;
				Tr.At.push_back(P);
			}
			if (K == 4) Tr.Fell = 30.0;
			Rec.Tracks.push_back(Tr);
		}
		return Rec;
	}

	/** The unit's place on the player's screen in Field() and Escorted(): the middle of the column, no leap at a loss. */
	bool PlaceAt(double T, double& X, double& Y)
	{
		X = 540.0 + 10.0 * std::min(T, 60.0);
		Y = 800.0;
		return true;
	}

	/** Field()'s tanks with twenty men of the same unit on foot 60 m behind them. */
	LandFeed::Recording Escorted()
	{
		LandFeed::Recording Rec = Field();
		for (int K = 0; K < 20; ++K)
		{
			LandFeed::Track Tr = Rec.Tracks[0];
			Tr.K = 5 + K;
			Tr.Role = "rifle";
			for (LandFeed::Point& P : Tr.At)
			{
				P.X -= 120.0;
				P.Y += 4.0 * K - 38.0;
			}
			Rec.Tracks.push_back(Tr);
		}
		return Rec;
	}

	struct Flown
	{
		/** The farthest the look-at was off the unit's middle once locked on, and in the seconds after the knock-out;
		 * the hardest the look-at was pushed, metres a second squared, once locked on. */
		double Off = 0.0, AtFall = 0.0, Rest = 0.0, Push = 0.0;
	};

	Flown Fly(const LandFeed::Recording& Rec, bool bLead, double Pace, bool bPlaces = false)
	{
		LandGeneralEye::Settings Set;
		Set.bLowByHand = Set.bStopShort = true;
		Set.bUnitLead = bLead;
		LandGeneralEye::Eye Eye;
		LandEye::World World;
		World.Height = [](double, double) { return 0.0; };
		Eye.Begin(Rec, World, LandGeneralEye::Vec(1500.0, 500.0, 0.0), 0.0, 250.0, Set);
		Flown Out;
		const double Dt = 1.0 / 60.0;
		double Battle = 5.0, Real = 0.0, WasX = 0.0, WasV = 0.0;
		// (the screen's place is as of the frame before, as in the game)
		double Shown = Battle;
		if (bPlaces) Eye.SetPlaces([&Shown](int Block, double& X, double& Y) { return Block == 7 && PlaceAt(Shown, X, Y); });
		auto Middle = [&](double& X, double& Y) { return bPlaces ? PlaceAt(Battle, X, Y) : Eye.BlockAt(7, Battle, X, Y); };
		bool bLocked = false;
		int Since = 0;
		while (Battle < 58.0)
		{
			LandGeneralEye::Input In;
			if (!bLocked) In.GoBlock = 7;
			In.bFollow = true;
			bLocked = true;
			Eye.Update(In, Dt, Battle);
			Shown = Battle;
			Real += Dt;
			double X = 0.0, Y = 0.0;
			Middle(X, Y);
			const double Off = std::hypot(Eye.LookAt().X - X, Eye.LookAt().Y - Y);
			// (the glide over to it, 3 s at the most; the last tank knocked out, the middle leaps 15 m: four seconds to take it in)
			const bool bFall = Battle > 30.0 - Dt * Pace && Battle < 30.0 + 4.0 * Pace;
			if (Real > 3.0 && !bFall) Out.Off = std::max(Out.Off, Off);
			if (Real > 3.0 && bFall) Out.AtFall = std::max(Out.AtFall, Off);
			const double V = (Eye.LookAt().X - WasX) / Dt;
			if (++Since > 200) Out.Push = std::max(Out.Push, std::abs(V - WasV) / Dt);
			WasX = Eye.LookAt().X;
			WasV = V;
			Battle += Dt * Pace;
		}
		// The clock held for two seconds: the view comes to stand over the unit.
		for (int K = 0; K < 120; ++K)
		{
			LandGeneralEye::Input In;
			In.bFollow = true;
			Eye.Update(In, Dt, Battle);
			Shown = Battle;
		}
		double X = 0.0, Y = 0.0;
		Middle(X, Y);
		Out.Rest = std::hypot(Eye.LookAt().X - X, Eye.LookAt().Y - Y);
		return Out;
	}
}

int main()
{
	const LandFeed::Recording Rec = Field();
	for (const double Pace : { 1.0, 2.0, 4.0 })
	{
		const Flown Was = Fly(Rec, false, Pace), Now = Fly(Rec, true, Pace);
		std::printf("the clock at x%.0f\n", Pace);
		std::printf("     off the unit, no lead: %.2f\n", Was.Off);
		Check(Now.Off < 1.5, "off the unit, led", Now.Off);
		Check(Now.AtFall < 16.0, "as the last tank is knocked out", Now.AtFall);
		Check(Now.Rest < 0.2, "with the clock held", Now.Rest);
		std::printf("     hardest push, no lead: %.0f\n", Was.Push);
		Check(Now.Push < 400.0, "hardest push, led", Now.Push);
	}
	const LandFeed::Recording With = Escorted();
	for (const double Pace : { 1.0, 4.0 })
	{
		LandGeneralEye::Eye Eye;
		LandEye::World World;
		World.Height = [](double, double) { return 0.0; };
		Eye.Begin(With, World, LandGeneralEye::Vec(1500.0, 500.0, 0.0), 0.0, 250.0, {});
		double Ax = 0.0, Ay = 0.0, Px = 0.0, Py = 0.0;
		Eye.BlockAt(7, 20.0, Ax, Ay);
		PlaceAt(20.0, Px, Py);
		const Flown Now = Fly(With, true, Pace, true);
		std::printf("infantry behind the tanks, the clock at x%.0f: the middle of them all lies %.0f m off the unit's frame\n", Pace, std::hypot(Ax - Px, Ay - Py));
		Check(Now.Off < 1.5, "off the unit's frame", Now.Off);
		Check(Now.AtFall < 1.5, "as the last tank is knocked out", Now.AtFall);
		Check(Now.Rest < 0.2, "with the clock held", Now.Rest);
		Check(Now.Push < 400.0, "hardest push", Now.Push);
	}
	std::printf("%s\n", Failures ? "FAIL" : "PASS: locked on, the view rides over the unit");
	return Failures ? 1 : 0;
}
