// The water a ship heaps up (Battle/FleetWake) has no steps in it: a step shows on the sea as a straight dark line beside
// her wake. Her waves are worked out lane by lane along her path, so anything taken at a lane's middle alone, or cut off
// at the edge of what is drawn, makes one. Built and run by run.sh.
#include "Battle/FleetWake.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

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
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
