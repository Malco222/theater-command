// How a raid over the campaign map is flown (Campaign/MapRaid.h), checked by itself over many raids thrown by dice: long ways
// and short hops, by day and by night, great bombers and small, one group and four. Nothing jumps, nothing turns on the spot,
// no two machines are in one place, the bombs fall on the town, everybody is home when the raid is over.
// Usage: plan_test [how many raids] [which dice]
#include "Campaign/MapRaid.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace Raid = TheaterMapRaid;
using Raid::FSpot;

namespace
{
	long Checks = 0, Faults = 0;
	std::map<std::string, long> Said;
	std::map<std::string, std::pair<double, std::string>> Worst;

	void Holds(bool bHolds, const char* Fault, const std::string& Where)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			if (Said[Fault]++ < 3) { std::printf("  FAULT: %s: %s\n", Fault, Where.c_str()); }
		}
	}
	/** The greatest of a number over all raids, and where it was. */
	void Most(const char* What, double Value, const std::string& Where)
	{
		auto& Now = Worst[What];
		if (Now.second.empty() || Value > Now.first) { Now = { Value, Where }; }
	}
	bool Whole(const FSpot& A) { return std::isfinite(A.X) && std::isfinite(A.Y) && std::isfinite(A.Z); }
	double Dot(const FSpot& A, const FSpot& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	std::string Text(const char* Format, ...)
	{
		char Line[300];
		va_list Rest;
		va_start(Rest, Format);
		std::vsnprintf(Line, sizeof Line, Format, Rest);
		va_end(Rest);
		return Line;
	}
}

int main(int Words, char** Word)
{
	const int Raids = Words > 1 ? std::atoi(Word[1]) : 300;
	std::mt19937 Chance(1226 + (Words > 2 ? std::atoi(Word[2]) : 0)), Fields(77u + static_cast<unsigned>(Words > 2 ? std::atoi(Word[2]) : 0));
	auto Lies = [&](double A, double B) { return A + (B - A) * (Fields() & 0xffffff) / 16777216.0; };
	auto Between = [&](double A, double B) { return A + (B - A) * (Chance() & 0xffffff) / 16777216.0; };
	int Brushed = 0, Crowded = 0;
	constexpr double Frame = 1.0 / 60.0, Step = Frame / Raid::Lasts;
	for (int K = 0; K < Raid::Rivals; ++K) { std::printf("  rival %d joins them at %.3f and leaves at %.3f\n", K, Raid::JoinsAt(K), Raid::LeavesAt(K)); }
	for (int R = 0; R < Raids; ++R)
	{
		Raid::FAsk Ask;
		Ask.Leg = R % 5 == 0 ? Between(10.0, 30.0) : Between(30.0, 420.0);
		Ask.Wings = Between(3.0, 6.0);
		Ask.Town = Between(5.0, 18.0);
		const int Before = R % 3 == 0 ? static_cast<int>(Between(1.0, 3.99)) : 0;
		Ask.Planes = R % 11 == 0 ? 6 : Before > 0 ? 3 : 9;
		Ask.bBombs = R % 11 != 0;
		Ask.bNight = Ask.bBombs && R % 4 == 1;
		Ask.Loss = Between(-0.05, 0.4);
		Ask.Late = Before > 0 ? 1.9 + 1.5 * Before : 0.0;
		Ask.Above = 0.55 * Before;
		// (the field of the fighters that meet them: beside the town or far off, whichever way it lies, long or short; or none)
		Ask.bField = R % 8 != 7;
		const double Within = R % 2 == 0 ? 90.0 : 16.0;
		if (R % 2 == 0) { Between(0.0, 1.0); Between(0.0, 1.0); } // (two throws spent, so that the raids stay those that were flown before there were fields)
		Ask.Rise = Ask.bField ? FSpot{ Ask.Leg + Lies(-Within, Within), Lies(-Within, Within), 0.3 } : FSpot{ Ask.Leg, 0.0, 1.0 };
		Ask.RunYaw = Lies(-3.2, 3.2);
		Ask.RunLong = Lies(3.0, 12.0);
		Ask.Parked = Lies(0.4, 0.65);
		Ask.Seed = Chance();
		const Raid::FPlan P = Raid::Plan(Ask);
		const std::string Which = Text("raid %d (leg %.0f, wings %.1f, %d machines, %s, late %.1f, loss %.2f)", R, Ask.Leg, Ask.Wings, P.Planes, Ask.bNight ? "night" : "day", Ask.Late, Ask.Loss);

		Holds(P.Down <= Raid::MostDown && P.Down <= std::max(P.Planes - 2, 0), "more are lost than may be", Which);
		for (int K = 0; K < P.Down; ++K)
		{
			Holds(P.Falling[K] > 0 && P.Falling[K] < P.Planes, "the leader is lost, or one who is not there", Which);
			Holds(P.Trailing != P.Falling[K], "the one that limps home is lost", Which);
			for (int J = 0; J < K; ++J) { Holds(P.Falling[J] != P.Falling[K], "one machine is lost twice", Which); }
			Holds(Raid::Strikes(P, K) < 0.93, "one goes down as the raid lands", Which);
		}
		Holds(P.Bombs == (Ask.bBombs ? P.Planes * Raid::BombsEach : 0), "the number of bombs", Which);
		// The bombs: they leave a bomber that is in the air and not yet hit, fall for about a second, and strike on the town or by it.
		double Inside = 0.0;
		for (int K = 0; K < P.Bombs; ++K)
		{
			const Raid::FBomb& B = P.Bomb[K];
			const int Lost = Raid::LostAs(P, B.Plane);
			Holds(Whole(B.From) && Whole(B.To) && B.Lands > B.Left && B.Left > 0.25 && B.Lands < 0.77, "when a bomb falls", Which + Text(" bomb %d: %.3f to %.3f", K, B.Left, B.Lands));
			Holds(Lost < 0 || B.Left < P.FallsAt[Lost] + 1.0e-9, "a bomb falls from a bomber that is going down", Which + Text(" bomb %d at %.3f, hit at %.3f", K, B.Left, Lost < 0 ? 0.0 : P.FallsAt[Lost]));
			Holds(Raid::Flown(P, B.Plane, B.Left).bShown, "a bomb falls from a bomber that is not there", Which);
			const double Off = std::hypot(B.To.X - P.Leg, B.To.Y);
			Inside += Off < 1.25 * Ask.Town + 2.0 ? 1.0 : 0.0;
			Most("a bomb from the middle of the town, in town radii", Off / Ask.Town, Which);
			FSpot Points;
			const FSpot Start = Raid::BombAt(B, B.Left, Points), End = Raid::BombAt(B, B.Lands, Points);
			Holds(Raid::Size(Start - B.From) < 1.0e-6 && Raid::Size(End - B.To) < 1.0e-6, "a bomb's two ends", Which);
		}
		if (P.Bombs > 0)
		{
			Holds(Inside >= 0.6 * P.Bombs, "most bombs miss the town", Which + Text(" town %.1f: %.0f of %d", Ask.Town, Inside, P.Bombs));
			Holds(P.FirstLands < 0.66, "the first bomb is late", Which + Text(" %.3f", P.FirstLands));
			Most("the first bomb strikes at (seconds)", P.FirstLands * Raid::Lasts, Which);
			Most("the last bomb strikes at (seconds)", P.Bomb[P.Bombs - 1].Lands * Raid::Lasts, Which);
		}

		// Every machine, frame by frame.
		struct FTold { FSpot Was, Before, Ahead, Up; int Seen = 0; bool bFell = false; };
		std::vector<FTold> Told(P.Planes + Raid::Guards + Raid::Rivals);
		double Furthest = 0.0;
		bool bBrushed = false, bCrowded = false;
		for (double Share = 0.0; Share <= 1.0 + Step; Share += Step)
		{
			std::vector<Raid::FPose> Now;
			for (int K = 0; K < P.Planes; ++K) { Now.push_back(Raid::Pose(P, K, Share)); }
			for (int K = 0; K < Raid::Guards; ++K) { Now.push_back(Raid::Guarded(P, K, Share)); Now.back().bShown &= !Ask.bNight; } // (none go with them by night)
			for (int K = 0; K < Raid::Rivals; ++K) { Now.push_back(Raid::Meets(P, K, Share)); }
			// (the greatest pace of the leader is the measure: how far may one go in a frame)
			const double Lead = (Raid::Run(P, Share + Step) - Raid::Run(P, Share - Step)) / 2.0;
			Furthest = std::max(Furthest, Lead);
			for (size_t K = 0; K < Now.size(); ++K)
			{
				const Raid::FPose& Pose = Now[K];
				FTold& T = Told[K];
				const bool bRival = K >= static_cast<size_t>(P.Planes + Raid::Guards);
				const std::string Here = Which + Text(" machine %d at %.3f", static_cast<int>(K), Share);
				Holds(Whole(Pose.At) && Whole(Pose.Ahead) && Whole(Pose.Up) && std::isfinite(Pose.Grown), "a machine is nowhere", Here);
				if (!Pose.bShown) { T.Seen = 0; continue; }
				Holds(std::fabs(Raid::Size(Pose.Ahead) - 1.0) < 1.0e-3 && std::fabs(Raid::Size(Pose.Up) - 1.0) < 1.0e-3 && std::fabs(Dot(Pose.Ahead, Pose.Up)) < 1.0e-3, "a machine is bent", Here);
				Holds(Pose.At.Z > -0.05, "a machine flies under the ground", Here + Text(" z %.2f", Pose.At.Z));
				Holds(Pose.Grown > 0.0 || bRival, "a machine has no size", Here);
				if (T.Seen >= 2 && !Pose.bFalling)
				{
					const FSpot Go = Pose.At - T.Was, Went = T.Was - T.Before;
					const double Bend = Raid::Size(Go - Went) / Ask.Wings - 0.12 * Raid::Size(Go) / Ask.Wings; // (more than an eighth of its pace)
					const char* Kind = bRival ? "a rival's change of pace in one frame beyond an eighth of it, in wingspans" : "a change of pace in one frame beyond an eighth of it, in wingspans";
					Most(Kind, Bend, Here);
					Holds(Bend < (Ask.Leg < 8.0 * Ask.Wings ? 0.11 : bRival ? 0.055 : 0.04), "a machine jerks", Here + Text(": %.3f wingspans", Bend));
					const double Turned = std::acos(std::min(1.0, std::max(-1.0, Dot(Pose.Ahead, T.Ahead)))) * 57.3, Rolled = std::acos(std::min(1.0, std::max(-1.0, Dot(Pose.Up, T.Up)))) * 57.3;
					Most(bRival ? "a rival turns its nose in one frame (degrees)" : "a machine turns its nose in one frame (degrees)", Turned, Here);
					Most(bRival ? "a rival rolls in one frame (degrees)" : "a machine rolls in one frame (degrees)", Rolled, Here);
					Holds(Turned < (bRival ? 12.5 : Pose.Grown > 0.95 && Share > 0.12 && Share < 0.88 && Ask.Leg > 9.0 * Ask.Wings ? 7.5 : 14.0), "a machine turns on the spot", Here + Text(": %.1f degrees", Turned));
					Holds(Rolled < (bRival ? 18.0 : Pose.Grown > 0.95 && Share > 0.12 && Share < 0.88 && Ask.Leg > 9.0 * Ask.Wings ? 7.5 : 14.0), "a machine flips over", Here + Text(": %.1f degrees", Rolled));
					// (it flies the way it points)
					if (Raid::Size(Go) > 0.02 * Ask.Wings) { Holds(Dot(Go, Pose.Ahead) > (Ask.Leg > 8.0 * Ask.Wings ? 0.7 : 0.15) * Raid::Size(Go), "a machine flies sideways", Here + Text(": %.2f", Dot(Go, Pose.Ahead) / Raid::Size(Go))); }
				}
				if (T.Seen >= 1 && Pose.bFalling)
				{
					const double Go = Raid::Size(Pose.At - T.Was);
					Holds(Go < 1.6 * Furthest + 0.2 * Ask.Wings, "one that goes down jumps", Here + Text(": %.2f", Go));
					Most("one that goes down, in one frame (wingspans)", Go / Ask.Wings, Here);
				}
				T.Before = T.Was; T.Was = Pose.At; T.Ahead = Pose.Ahead; T.Up = Pose.Up; ++T.Seen; T.bFell |= Pose.bFalling;
			}
			// Those that meet them, on their field: there from the first moment to the last, never smaller than they stand, on the line of the
			// runway and pointing along it, one behind another, and none runs into the one before it.
			for (int K = 0; Ask.bField && K < Raid::Rivals; ++K)
			{
				const Raid::FPose& One = Now[P.Planes + Raid::Guards + K];
				const std::string Here = Which + Text(" fighter %d at %.3f", K, Share);
				Holds(One.bShown && One.Grown > Ask.Parked - 1.0e-6 && One.Grown < 1.0 + 1.0e-6, "a fighter is not there, or of no size", Here);
				Holds(Share > 0.004 || One.Aloft < 1.0e-6, "a fighter is in the air as the raid begins", Here);
				Holds(Share < 0.99 || One.Aloft < 1.0e-6, "a fighter is in the air as the raid ends", Here);
				if (One.Aloft < 1.0e-4)
				{
					const double DX = One.At.X - Ask.Rise.X, DY = One.At.Y - Ask.Rise.Y, CX = std::cos(Ask.RunYaw), CY = std::sin(Ask.RunYaw);
					Holds(std::fabs(-CY * DX + CX * DY) < 0.05 && std::fabs(CX * DX + CY * DY) < std::max(0.5 * Ask.RunLong, 6.0 * Ask.Parked) + 1.2, "a fighter on its wheels is off the runway", Here + Text(": %.2f across, %.2f along of %.1f", -CY * DX + CX * DY, CX * DX + CY * DY, Ask.RunLong));
					Holds(std::fabs(CX * One.Ahead.X + CY * One.Ahead.Y) > 0.999 && std::fabs(One.At.Z - Ask.Rise.Z) < 0.01, "a fighter rolls sideways", Here);
				}
				for (int J = 0; J < K; ++J)
				{
					const Raid::FPose& Other = Now[P.Planes + Raid::Guards + J];
					const double Far = Raid::Size(One.At - Other.At) / (2.1 * Ask.Parked);
					if (One.Aloft < 0.15 && Other.Aloft < 0.15) { Most("on the field: nearest to another, less than nothing (lengths)", -Far, Here + Text(" and %d", J)); 
						// (on their wheels never; just off the ground, where their ways part, now and then in the space of a frame or two)
						const bool bApart = Far > std::min(0.95, 0.16 * std::max(Ask.RunLong, 1.0) / (2.1 * Ask.Parked));
						Holds(bApart || (One.Aloft > 1.0e-4 && Other.Aloft > 1.0e-4), "two fighters touch on their field", Here + Text(" and %d: %.2f", J, Far));
						bCrowded |= !bApart;
					}
				}
			}
			// No two in one place: over the whole flight but the ends, where they stream off the field and on to it.
			const double Lead0 = Raid::Run(P, Share);
			const bool bAloft = Lead0 > 1.3 * P.FormsIn + P.Last && Lead0 < P.Total - 1.6 * P.FormsIn - P.Last;
			if (bAloft && Ask.Leg > 30.0)
			{
				for (size_t A = 0; A < Now.size(); ++A)
				{
					for (size_t B = A + 1; B < Now.size(); ++B)
					{
						const bool bRival = B >= static_cast<size_t>(P.Planes + Raid::Guards);
						if (!Now[A].bShown || !Now[B].bShown || (bRival && (Share < 0.30 || Share > 0.72))) { continue; }
						const double Far = Raid::Size(Now[A].At - Now[B].At) / Ask.Wings;
						const bool bGuard = !bRival && B >= static_cast<size_t>(P.Planes);
						const char* Kind = bGuard ? "guards: nearest to another, less than nothing (wingspans)" : bRival ? "rivals: nearest to another, less than nothing (wingspans)" : Now[A].bFalling || Now[B].bFalling ? "going down: nearest to another, less than nothing (wingspans)" : "nearest to another, less than nothing (wingspans)";
						Most(Kind, -Far, Which + Text(" %d and %d at %.3f", static_cast<int>(A), static_cast<int>(B), Share));
						if (bRival && Far < 0.12) { bBrushed = true; }
						Holds(Far > (bRival ? 0.04 : Now[A].bFalling || Now[B].bFalling ? 0.25 : B >= static_cast<size_t>(P.Planes) ? 0.3 : 0.4), "two machines touch", Which + Text(" %d and %d at %.3f: %.2f wingspans", static_cast<int>(A), static_cast<int>(B), Share, Far));
					}
				}
			}
		}
		Brushed += bBrushed ? 1 : 0; Crowded += bCrowded ? 1 : 0;
		for (int K = 0; K < Raid::Rivals; ++K)
		{
			for (const Raid::FWay* Way : { &P.Comes[K], &P.Goes[K] })
			{
				Holds(Way->Long > 0.0 && Way->Starts > 0.0 && Way->Ends < 1.0 && Way->Ends > Way->Starts + 0.1, "a fighter's way takes no time, or is none", Which + Text(" fighter %d: %.1f from %.3f to %.3f", K, Way->Long, Way->Starts, Way->Ends));
				Most("a fighter's way, in map units a second", Way->Long / (Way->Ends - Way->Starts) / Raid::Lasts, Which);
			}
		}
		Most("the fastest, in wingspans a second", Furthest / Ask.Wings / Frame, Which);
		// Everybody is home when it is over, or was seen to go down.
		for (int K = 0; K < P.Planes; ++K)
		{
			const int Lost = Raid::LostAs(P, K);
			Holds(Told[K].bFell == (Lost >= 0), "one goes down that is not lost, or the other way about", Which);
			Holds(!Raid::Pose(P, K, 1.0).bShown, "one is still in the air when the raid is over", Which);
			if (Lost < 0)
			{
				const Raid::FPose End = Raid::Pose(P, K, 0.999);
				const double Off = std::hypot(End.At.X, End.At.Y);
				Most("from the field as the raid ends, in wingspans", Off / Ask.Wings, Which + Text(" machine %d", K));
				Holds(!End.bShown || Off < 1.5 * Ask.Wings + 0.06 * P.Total, "one is far from home as the raid ends", Which + Text(" machine %d: %.1f of %.0f", K, Off, P.Total));
			}
			else
			{
				const FSpot End = Raid::Pose(P, K, Raid::Strikes(P, Lost) - 1.0e-5).At;
				Holds(std::fabs(End.Z) < 0.1, "one that goes down does not reach the ground", Which + Text(" %.2f", End.Z));
			}
		}
	}
	for (const auto& Each : Worst) { std::printf("  %9.3f  %s: %s\n", Each.second.first, Each.first.c_str(), Each.second.second.c_str()); }
	Holds(Brushed * 50 <= Raids, "fighters brush past a bomber too often", Text("in %d raids of %d", Brushed, Raids));
	Holds(Crowded * 50 <= Raids, "fighters crowd one another as they leave their field", Text("in %d raids of %d", Crowded, Raids));
	std::printf("  in %d raids a fighter that meets them comes nearer than an eighth of a wingspan to something\n%d raids, %ld checks, %ld faults\n", Brushed, Raids, Checks, Faults);
	return Faults > 0;
}
