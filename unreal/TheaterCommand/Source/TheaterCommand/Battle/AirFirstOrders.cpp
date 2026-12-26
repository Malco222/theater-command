#include "Battle/AirFirstOrders.h"

#include <algorithm>
#include <cmath>

namespace AirFirstOrders
{
	namespace
	{
		/** Two formations fight from this near (book.ts SKY.contact, by day: no night raid is fought out), and the fastest a
		 * raid and fighters close on one another, in metres an air second (SKY.speed: a bomber's cruise and a fighter's). */
		constexpr double ContactM = 3000.0, ClosingMs = 85.0 + 120.0;
		/** The spare battle seconds a climb must have to be called in time. */
		constexpr double SpareS = 10.0;
		constexpr double Never = 1e9;

		bool Flies(const AirShow::Group& G)
		{
			return G.Figures > 0 && G.Doing != AirShow::Act::Down && G.Doing != AirShow::Act::Rout && G.Job != "wait" && G.Job != "home"
				&& G.State != "gone" && G.State != "withdrawn" && G.State != "routing";
		}

		bool CanClimb(const AirShow::Group& G) { return G.bFighter && Flies(G) && G.Job != "strafe"; }

		/** Battle seconds until the two meet if neither changes course: Never where they pass clear. */
		double OnCourse(const AirShow::Group& Mine, const AirShow::Group& Theirs)
		{
			// (a squadron on patrol or holding goes round its place: as standing there)
			const bool bStays = Mine.Job == "patrol" || Mine.Job == "hold";
			const double Rx = Theirs.X - Mine.X, Ry = Theirs.Y - Mine.Y;
			const double Vx = std::sin(Theirs.Face) * Theirs.Speed - (bStays ? 0.0 : std::sin(Mine.Face) * Mine.Speed);
			const double Vy = std::cos(Theirs.Face) * Theirs.Speed - (bStays ? 0.0 : std::cos(Mine.Face) * Mine.Speed);
			const double C = Rx * Rx + Ry * Ry - ContactM * ContactM;
			if (C <= 0.0) return 0.0;
			const double A = Vx * Vx + Vy * Vy, B = Rx * Vx + Ry * Vy, Under = B * B - A * C;
			return A <= 1e-9 || B >= 0.0 || Under < 0.0 ? Never : (-B - std::sqrt(Under)) / A;
		}
	}

	Weighed Weigh(const std::map<int, AirShow::Group>& Groups, int Side, const std::vector<int>& Asked, double TargetX, double TargetY, double Scale)
	{
		Weighed Out;
		const double Air = std::max(Scale, 0.1);
		bool bLevel = false, bAnyUp = false, bAnyFights = false;
		double Spare = Never, SpareAsFlown = Never;
		for (const auto& [Id, Mine] : Groups)
		{
			if (Mine.Side != Side || !CanClimb(Mine) || (!Asked.empty() && std::find(Asked.begin(), Asked.end(), Id) == Asked.end())) continue;
			if (Mine.CountAlt >= UpThereM)
			{
				bAnyUp = true;
				continue;
			}
			Out.Who.push_back(Id);
			if (Mine.Doing == AirShow::Act::Fight || Mine.Engaged >= 0)
			{
				bAnyFights = true;
				continue;
			}
			const double Needs = (HighM - Mine.CountAlt) / StepM * StepAirS / Air;
			double Soonest = Never, AsFlown = Never;
			bool bSeen = false;
			for (const auto& Other : Groups)
			{
				const AirShow::Group& Theirs = Other.second;
				// (the raider's fighters look out for fighters; to the defender's the whole raid is the enemy)
				if (Theirs.Side == Side || !Flies(Theirs) || (Side == 0 && !Theirs.bFighter)) continue;
				bSeen = true;
				bLevel = bLevel || (Theirs.bFighter && Theirs.CountAlt >= UpThereM);
				Soonest = std::min(Soonest, std::max(0.0, std::hypot(Theirs.X - Mine.X, Theirs.Y - Mine.Y) - ContactM) / ClosingMs / Air);
				AsFlown = std::min(AsFlown, OnCourse(Mine, Theirs));
			}
			if (!bSeen)
			{
				// (nobody in sight: the enemy waits round the target, or comes from there)
				Soonest = std::hypot(TargetX - Mine.X, TargetY - Mine.Y) / ClosingMs / Air;
			}
			Spare = std::min(Spare, Soonest - Needs);
			SpareAsFlown = std::min(SpareAsFlown, AsFlown - Needs);
		}
		if (Out.Who.empty()) Out.Now = bAnyUp ? Climb::Up : Climb::None;
		else if (bAnyFights) Out.Now = Climb::Fighting;
		else if (Spare < SpareS && SpareAsFlown < 0.0) Out.Now = Climb::Late;
		else if (bLevel) Out.Now = Climb::Level;
		else Out.Now = Spare >= SpareS ? Climb::Ready : Climb::Close;
		return Out;
	}

	std::string HighSays(Climb Now)
	{
		switch (Now)
		{
			case Climb::Ready: return "Climb above them: there is time. It takes about a minute on the clock. From above, fighters dive first and hit harder.";
			case Climb::Close: return "The climb takes about a minute on the clock. If they meet the enemy on the way up, they hit less hard.";
			case Climb::Late: return "Too late to climb above them: they would meet the enemy on the way up, and hit less hard.";
			case Climb::Fighting: return "They are in a fight. Until they are up, about a minute on the clock, they hit less hard.";
			case Climb::None: case Climb::Up: case Climb::Level: break;
		}
		return std::string();
	}

	bool Asks(const std::map<int, AirShow::Group>& Groups, int Side, double TargetX, double TargetY, double Scale)
	{
		const bool bGrounded = std::any_of(Groups.begin(), Groups.end(), [Side](const auto& Each)
		{
			const AirShow::Group& G = Each.second;
			return G.Side == Side && G.bFighter && G.Figures > 0 && G.Job == "wait" && G.State != "gone" && G.State != "withdrawn";
		});
		return bGrounded || Offers(Weigh(Groups, Side, {}, TargetX, TargetY, Scale).Now);
	}

	std::vector<int> FirstWord::Next(const std::map<int, AirShow::Group>& Groups, int Side, double TargetX, double TargetY, double Scale, bool bMet)
	{
		std::vector<int> Now;
		bOver = bOver || (bGiven && bMet);
		if (!bGiven || bWaits || bOver) return Now;
		for (const auto& [Id, Mine] : Groups)
		{
			if (Went.count(Id) && Mine.CountAlt >= HighM - 100.0) Reached.insert(Id);
			// (each for itself: one that would be caught on the way up stays as it is, and the rest go)
			if (Mine.Side != Side || !CanClimb(Mine) || Went.count(Id) || !Offers(Weigh(Groups, Side, { Id }, TargetX, TargetY, Scale).Now)) continue;
			Went.insert(Id);
			Now.push_back(Id);
		}
		return Now;
	}

	std::string FilmAsks(const FirstWord& Word)
	{
		return Word.Waits() ? "YOUR FIGHTERS GO HIGH, AS LAST TIME" : Word.Given() ? "YOUR FIGHTERS GO HIGH" : "SEND YOUR FIGHTERS HIGH";
	}

	std::string FilmSays(const FirstWord& Word)
	{
		return Word.Waits() ? "Press U to leave it to your staff." : Word.Given() ? "They get above the enemy, if there is time." : "From above, they dive first and hit harder.";
	}

	std::string MetSays(int Sent, int There)
	{
		if (There > 0) return "Your fighters come from above, as you ordered.";
		return Sent > 0 ? "They met the enemy before your fighters were up." : "There was no time to climb above them.";
	}
}
