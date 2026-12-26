#include "Battle/LandMoments.h"

#include <algorithm>
#include <cmath>

namespace LandMoments
{
	bool IsMany(const std::string& Name)
	{
		for (const char* Of : { " machine guns", " mortars", " MGs" })
		{
			const std::string End = Of;
			if (Name.size() > End.size() && Name.compare(Name.size() - End.size(), End.size(), End) == 0) return true;
		}
		return false;
	}

	std::string NameIs(const LandFeed::Block* Unit)
	{
		return Unit == nullptr ? std::string("Your unit is") : Unit->Name + (IsMany(Unit->Name) ? " are" : " is");
	}

	namespace
	{
		/** Units that come into a fight within this of one another are one moment (battle seconds). */
		constexpr double OneClash = 15.0;
		/** A unit is told as hit from the side again only after this. */
		constexpr double SideAgain = 60.0;
		/** Hit from the side is a call for him only with an enemy this near it that is no battery (metres): under far guns the
		 * same units were "hit from behind" nineteen times in one quiet, and the key N stopped at every one (the land testers,
		 * 26 December 2026). */
		constexpr double SideNear = 900.0;
		/** A unit is where he sent it this near the point (metres). */
		constexpr double There = 80.0;
		/** A dispatch and a view this near each other tell of the same shots (battle seconds). */
		constexpr double SameShots = 3.0;

		/** How much a moment asks for him, the most first; and how long after it he may still be taken to it (battle
		 * seconds; one that wavers, for as long as it does). */
		struct Weight
		{
			Kind What;
			int Much;
			double Stands;
		};
		constexpr Weight Weights[] = {
			{ Kind::Shaken, 6, 30.0 },
			{ Kind::Running, 5, 8.0 },
			// (a fight going against a unit comes before a hit from the side, which it may stand well)
			{ Kind::Losing, 4, 15.0 },
			{ Kind::Side, 3, 8.0 },
			{ Kind::EnemyRuns, 3, 8.0 },
			{ Kind::Arrived, 3, 20.0 },
			{ Kind::Help, 2, 12.0 },
			{ Kind::Shots, 1, 6.0 },
			{ Kind::NearBreak, 0, 0.0 },
			{ Kind::Broken, 0, 0.0 },
			{ Kind::LastMinute, 0, 0.0 } };

		const Weight& WeightOf(Kind What)
		{
			for (const Weight& One : Weights)
			{
				if (One.What == What) return One;
			}
			return Weights[0];
		}

		const LandFeed::Unit* UnitIn(const LandFeed::View* V, int Block)
		{
			if (!V) return nullptr;
			for (const LandFeed::Unit& U : V->Units)
			{
				if (U.Id == Block) return &U;
			}
			return nullptr;
		}

		/** A battery or a mortar team: it fires from the first second, from far back. */
		bool FiresFromFar(const LandFeed::Recording& Rec, int Block)
		{
			const LandFeed::Block* B = Rec.BlockOf(Block);
			return B && (B->Kind == "art" || B->Team == "mor");
		}

		/** His unit is in a fight, or an enemy he knows of stands within SideNear of it, one that is no battery. */
		bool FoeNear(const LandFeed::Recording& Rec, double T, int Block)
		{
			const LandFeed::View* V = Rec.ViewAt(T);
			const LandFeed::Unit* U = UnitIn(V, Block);
			if (U && U->Engaged >= 0 && !FiresFromFar(Rec, U->Engaged)) return true;
			return U && std::any_of(V->Units.begin(), V->Units.end(), [&](const LandFeed::Unit& E)
			{
				return E.Side != Rec.Me && E.bKnown && !E.bVague && (E.State == "steady" || E.State == "wavering") && !FiresFromFar(Rec, E.Id) && std::hypot(E.X - U->X, E.Y - U->Y) <= SideNear;
			});
		}

		/** One of his units is in a fight in a view (his guns fire all day): the first of them, null none. */
		const LandFeed::Unit* InFight(const LandFeed::Recording& Rec, const LandFeed::View& V)
		{
			for (const LandFeed::Unit& U : V.Units)
			{
				if (U.Side == Rec.Me && U.Engaged >= 0 && !FiresFromFar(Rec, U.Id)) return &U;
			}
			return nullptr;
		}

		/** Capitals, letters past ASCII as they are (the rules' names are written in it). */
		std::string Capitals(std::string Words)
		{
			for (char& C : Words)
			{
				if (C >= 'a' && C <= 'z') C = static_cast<char>(C - 'a' + 'A');
			}
			return Words;
		}
	}

	Book::Mine& Book::OwnOf(int Block)
	{
		for (Mine& One : Own)
		{
			if (One.Block == Block) return One;
		}
		Own.push_back({});
		Own.back().Block = Block;
		return Own.back();
	}

	void Book::Add(const Moment& M)
	{
		// (in time's order: a unit's arrival is read from the views, which come after the events of the same seconds)
		const auto At = std::upper_bound(Moments.begin(), Moments.end(), M.T, [](double T, const Moment& Each) { return T < Each.T; });
		Moments.insert(At, M);
	}

	void Book::Read(const LandFeed::Recording& Rec)
	{
		if (Rec.Events.size() < EventsRead || Rec.Views.size() < ViewsRead || Rec.Fought < ReadTo - 1e-6)
		{
			*this = Book();
		}
		ReadTo = Rec.Fought;
		if (!Rec.bLive || Rec.Me < 0 || Rec.bSetup)
		{
			return;
		}
		for (; EventsRead < Rec.Events.size(); ++EventsRead)
		{
			const LandFeed::Event& E = Rec.Events[EventsRead];
			// (a dispatch with no words is one the player is not to know of)
			if (E.Text.empty()) continue;
			Moment M;
			M.T = E.T;
			M.Unit = E.Unit;
			M.bMine = LandFeed::SideOf(E.Side) == Rec.Me;
			M.Words = E.Text;
			if (E.What == "contact")
			{
				if (E.Unit < 0 || FiresFromFar(Rec, E.Unit)) continue;
				const bool bSame = E.T - ShotsAt < OneClash;
				ShotsAt = E.T;
				if (bSame) continue;
				M.What = Kind::Shots;
			}
			else if (E.What == "wavering" && M.bMine) M.What = Kind::Shaken;
			else if (E.What == "routing") M.What = M.bMine ? Kind::Running : Kind::EnemyRuns;
			else if (E.What == "flanked" && M.bMine && E.Unit >= 0)
			{
				Mine& Unit = OwnOf(E.Unit);
				if (E.T - Unit.SideAt < SideAgain || !FoeNear(Rec, E.T, E.Unit)) continue;
				Unit.SideAt = E.T;
				M.What = Kind::Side;
			}
			else if ((E.What == "land:joined" || E.What == "land:relieved") && M.bMine) M.What = Kind::Help;
			else if (E.What == "nearBreak" || E.What == "land:cracks") M.What = Kind::NearBreak;
			else if (E.What == "broken") M.What = Kind::Broken;
			else continue;
			Add(M);
		}
		for (; ViewsRead < Rec.Views.size(); ++ViewsRead)
		{
			const LandFeed::View& V = Rec.Views[ViewsRead];
			// (a fight that begins again after a lull has no dispatch of its own, each unit's first shots alone do)
			if (const LandFeed::Unit* U = InFight(Rec, V))
			{
				if (V.T - FoughtAt >= Lull && std::fabs(V.T - ShotsAt) >= SameShots)
				{
					Moment M;
					M.T = V.T;
					M.What = Kind::Shots;
					M.Unit = U->Id;
					M.bMine = true;
					const LandFeed::Block* B = Rec.BlockOf(U->Id);
					M.Words = NameIs(B) + " in action.";
					Add(M);
					ShotsAt = V.T;
				}
				FoughtAt = V.T;
			}
			for (const LandFeed::Unit& U : V.Units)
			{
				if (U.Side != Rec.Me) continue;
				Mine& Unit = OwnOf(U.Id);
				const bool bMarches = U.bTaken && U.OrderKind == "move";
				if (Unit.bMarching && !bMarches && U.bTaken && U.OrderKind.empty() && U.State == "steady" && U.Engaged < 0
					&& std::hypot(U.X - Unit.ToX, U.Y - Unit.ToY) <= There)
				{
					Moment M;
					M.T = V.T;
					M.What = Kind::Arrived;
					M.Unit = U.Id;
					M.bMine = true;
					const LandFeed::Block* B = Rec.BlockOf(U.Id);
					M.Words = NameIs(B) + (B && IsMany(B->Name) ? " where you sent them." : " where you sent it.");
					Add(M);
				}
				Unit.bMarching = bMarches;
				if (bMarches)
				{
					Unit.ToX = U.OrderX;
					Unit.ToY = U.OrderY;
				}
			}
		}
		// (the clock's own: his last minute, where the day is long enough to have one worth telling)
		if (Rec.Limit > 120.0 && std::none_of(Moments.begin(), Moments.end(), [](const Moment& M) { return M.What == Kind::LastMinute; }))
		{
			Moment M;
			M.T = Rec.Limit - 60.0;
			M.What = Kind::LastMinute;
			M.Words = "One minute left.";
			Add(M);
		}
		// (an army has broken: the chase runs on past the day's last minute, and nobody waits for it)
		if (Rec.After > 0)
		{
			for (Moment& M : Moments)
			{
				if (M.What == Kind::LastMinute && M.T > Rec.AfterAt) M.bSeen = true;
			}
		}
	}

	int Book::Here(const LandFeed::Recording& Rec, double Battle) const
	{
		if (Rec.bOver && Battle >= Rec.End - 1e-6) return -1; // (decided: nothing on the field is news any more)
		const LandFeed::View* V = Rec.ViewAt(Battle);
		bool bApart[2] = { false, false };
		for (const LandFeed::Event& E : Rec.Events)
		{
			if (E.What == "land:cracks" && E.T <= Battle) bApart[LandFeed::SideOf(E.Side) == Rec.Me ? 0 : 1] = true;
		}
		int Best = -1;
		for (size_t K = 0; K < Moments.size() && Moments[K].T <= Battle; ++K)
		{
			const Moment& M = Moments[K];
			const Weight& W = WeightOf(M.What);
			if (M.bSeen || W.Much <= 0 || M.Unit < 0 || Battle - M.T > W.Stands) continue;
			// (an army that comes apart runs unit by unit, a plate every one or two seconds: the line at the top says it once)
			if (bApart[M.bMine ? 0 : 1] && (M.What == Kind::Shaken || M.What == Kind::Running || M.What == Kind::Losing || M.What == Kind::Side || M.What == Kind::EnemyRuns)) continue;
			const LandFeed::Unit* U = UnitIn(V, M.Unit);
			if (!U || U->State == "gone" || U->State == "withdrawn" || (!M.bMine && !U->bKnown)) continue;
			// (over: it steadied, or it ran, which is told by itself)
			if (M.What == Kind::Shaken && U->State != "wavering") continue;
			if (M.What == Kind::Side && U->State == "routing") continue;
			if (M.What == Kind::Arrived && (!U->OrderKind.empty() || U->OrderIn >= 0.0 || U->Engaged >= 0)) continue;
			// (over: it wavers, which is told by itself, or it is out of the fight)
			if (M.What == Kind::Losing && (U->State != "steady" || U->Engaged < 0)) continue;
			if (Best < 0 || W.Much >= WeightOf(Moments[static_cast<size_t>(Best)].What).Much) Best = static_cast<int>(K);
		}
		return Best;
	}

	int Book::Next(double Battle) const
	{
		for (size_t K = 0; K < Moments.size(); ++K)
		{
			if (Moments[K].T > Battle && !Moments[K].bSeen) return static_cast<int>(K);
		}
		return -1;
	}

	int Book::BestFrom(int From, double Window) const
	{
		if (From < 0 || From >= static_cast<int>(Moments.size())) return From;
		int Best = From;
		const double Until = Moments[static_cast<size_t>(From)].T + Window;
		for (size_t K = static_cast<size_t>(From) + 1; K < Moments.size() && Moments[K].T <= Until; ++K)
		{
			if (!Moments[K].bSeen && Moments[K].Unit >= 0 && WeightOf(Moments[K].What).Much > WeightOf(Moments[static_cast<size_t>(Best)].What).Much) Best = static_cast<int>(K);
		}
		return Best;
	}

	void Book::See(int Which, double Until)
	{
		if (Which < 0 || Which >= static_cast<int>(Moments.size())) return;
		const int Unit = Moments[static_cast<size_t>(Which)].Unit;
		Moments[static_cast<size_t>(Which)].bSeen = true;
		for (Moment& M : Moments)
		{
			// (its unit's running is news of its own, never told by its wavering)
			if (Unit >= 0 && M.Unit == Unit && M.T <= Until && M.What != Kind::Running) M.bSeen = true;
		}
	}

	void Book::Losing(const LandFeed::Recording& Rec, double T, int Unit)
	{
		if (Unit < 0 || T - LosingAt < LosingApart) return;
		for (const Moment& M : Moments)
		{
			if (M.What == Kind::Losing && M.Unit == Unit && T - M.T < LosingAgain) return;
		}
		LosingAt = T;
		Moment M;
		M.T = T;
		M.What = Kind::Losing;
		M.Unit = Unit;
		M.bMine = true;
		const LandFeed::Block* B = Rec.BlockOf(Unit);
		M.Words = NameIs(B) + (B && IsMany(B->Name) ? " losing their fight." : " losing its fight.");
		Add(M);
	}

	void Book::NotLosing(int Unit, double Battle)
	{
		for (Moment& M : Moments)
		{
			if (M.What == Kind::Losing && M.Unit == Unit && M.T <= Battle) M.bSeen = true;
		}
	}

	void Book::HoldsItsSide(int Unit, double Battle)
	{
		for (Moment& M : Moments)
		{
			if (M.What == Kind::Side && M.Unit == Unit && M.T <= Battle) M.bSeen = true;
		}
	}

	bool Book::OnlyGuns(const LandFeed::Recording& Rec, double Battle)
	{
		// (over the last seconds, not this very one: between two salvos the word would come and go)
		for (size_t K = Rec.Views.size(); K-- > 0 && Rec.Views[K].T > Battle - Lull;)
		{
			if (Rec.Views[K].T > Battle) continue;
			for (const LandFeed::Unit& U : Rec.Views[K].Units)
			{
				if (U.bKnown && U.Engaged >= 0 && FiresFromFar(Rec, U.Id)) return true;
			}
		}
		return false;
	}

	bool Book::IsQuiet(const LandFeed::Recording& Rec, double Battle) const
	{
		if (!Rec.bLive || Rec.Me < 0 || Rec.bSetup || Rec.After > 0 || (Rec.bOver && Battle >= Rec.End - Soon)) return false;
		if (Here(Rec, Battle) >= 0) return false;
		for (const Moment& M : Moments)
		{
			// (first shots are told of a moment before the views show the fight they begin)
			if (M.T > (M.What == Kind::Shots ? Battle - Lull : Battle) && M.T - Battle <= Soon) return false;
		}
		const LandFeed::View* Now = Rec.ViewAt(Battle);
		if (!Now || InFight(Rec, *Now)) return false;
		for (size_t K = Rec.Views.size(); K-- > 0 && Rec.Views[K].T > Battle - Lull;)
		{
			if (Rec.Views[K].T <= Battle && InFight(Rec, Rec.Views[K])) return false;
		}
		return true;
	}

	int Book::Hardest(const LandFeed::Recording& Rec, double Battle, int Not) const
	{
		const LandFeed::View* V = Rec.ViewAt(Battle);
		const LandFeed::Unit* Worst = nullptr;
		if (!V || Rec.Me < 0) return -1;
		for (const LandFeed::Unit& U : V->Units)
		{
			if (U.Side != Rec.Me || U.Id == Not || U.Engaged < 0 || U.State == "gone" || U.State == "withdrawn" || FiresFromFar(Rec, U.Id)) continue;
			if (!Worst || U.Mor < Worst->Mor) Worst = &U;
		}
		return Worst ? Worst->Id : -1;
	}

	bool Book::PlaceOf(const LandFeed::Recording& Rec, int Which, double Battle, double& OutX, double& OutY) const
	{
		if (Which < 0 || Which >= static_cast<int>(Moments.size())) return false;
		const Moment& M = Moments[static_cast<size_t>(Which)];
		const LandFeed::Unit* U = M.Unit >= 0 ? UnitIn(Rec.ViewAt(Battle), M.Unit) : nullptr;
		if (!U || (!M.bMine && !U->bKnown)) return false;
		OutX = U->X;
		OutY = U->Y;
		return true;
	}

	Book Book::Onward() const
	{
		Book Out = *this;
		Out.EventsRead = Out.ViewsRead = 0;
		Out.ReadTo = -1.0;
		return Out;
	}

	void Scout::Begin(const LandFeed::Recording& Rec, const Book& Of)
	{
		Clear();
		bOut = true;
		// (what the book asks of a recording, and nothing of the men)
		Ahead.bLive = Rec.bLive;
		Ahead.Me = Rec.Me;
		Ahead.Limit = Rec.Limit;
		Ahead.Contact = Rec.Contact;
		Ahead.Fought = Rec.Fought;
		Ahead.Blocks = Rec.Blocks;
		Found = Of.Onward();
	}

	bool Scout::Take(const std::string& Piece, std::string& OutWhy)
	{
		LandFeed::Grown Grown;
		if (!bOut || !LandFeed::AppendDelta(Piece, Ahead, Grown, OutWhy)) return false;
		Found.Read(Ahead);
		return true;
	}

	double Scout::Goal(double Battle) const
	{
		const int Which = bOut ? Found.Next(Battle) : -1;
		const double At = Which >= 0 ? Found.All()[static_cast<size_t>(Which)].T : -1.0;
		// (the day's last minute is known from the start: told only once he has seen that nothing comes before it)
		return At >= 0.0 && At <= Ahead.Fought + 1e-6 ? At : -1.0;
	}

	void Skip::Start(double Battle, bool bQuickly)
	{
		if (IsOn()) return;
		Clear();
		Now = Phase::Down;
		Began = Sweep = Battle;
		bQuick = bQuickly;
	}

	void Skip::Goal(double At)
	{
		if (bQuick && GoalAt < 0.0) GoalAt = At;
	}

	void Skip::Stop()
	{
		bStopped = bStopped || (Now != Phase::Off && Now != Phase::Up);
	}

	Skip::Frame Skip::Step(double Real, double Battle, const LandFeed::Recording& Rec, Book& Of)
	{
		Frame Out;
		Out.Battle = Battle;
		if (Now == Phase::Off) return Out;
		// (as far as the picture may come: short of what the rules have fought by enough that whatever they find next can
		// still be seen to happen; a battle fought to its end is known to its end)
		const double Most = std::max(Battle, Rec.bOver ? Rec.End : Rec.Fought - Before - 0.1);
		Age += Real;
		All += Real;
		if (bQuick && !bPassing && GoalAt >= 0.0 && !bStopped && Cover() >= Dark)
		{
			// (nothing he orders reaches the battle from here on, so what the scout found is what will be)
			const double To = GoalAt - Before - Settle;
			bPassing = To - Rec.Fought >= LeastPass;
			bQuick = bPassing;
			if (bPassing)
			{
				Out.PassTo = To;
				SetOut = LastFought = Rec.Fought;
			}
		}
		switch (Now)
		{
		case Phase::Down:
			Out.Battle = std::min(Most, Battle + Real * Plain);
			if (bStopped && !bPassing)
			{
				// (thought better of: the cover lifts from where it has come to)
				Age = UpS * (1.0 - std::clamp(Age / DownS, 0.0, 1.0));
				Now = Phase::Up;
			}
			else if (Age >= DownS)
			{
				Now = Phase::Under;
				Age = 0.0;
			}
			break;
		case Phase::Under:
		{
			if (bQuick)
			{
				Quickly(Real, Battle, Rec, Of, Out);
				break;
			}
			const int Ahead = Of.Next(Battle);
			Found = Ahead;
			FoundAt = Ahead >= 0 ? Of.All()[static_cast<size_t>(Ahead)].T : -1.0;
			const double Until = Ahead >= 0 ? std::clamp(FoundAt - Before, Battle, std::max(Battle, Most)) : Most;
			const bool bEnd = Rec.bOver && Ahead < 0;
			// (it gathers pace, and slows as it comes up to the place)
			const double Pace = std::min({ Fast, Plain + Age * 16.0, Plain + std::max(0.0, Until - Battle) * 4.0 });
			Out.Battle = bStopped ? Battle : std::min(Until, Battle + Real * Pace);
			Still = Out.Battle > Battle + 1e-6 ? 0.0 : Still + Real;
			const bool bThere = Ahead >= 0 && Out.Battle >= FoundAt - Before - 1e-6;
			const bool bDone = bEnd && Out.Battle >= Rec.End - 1e-6;
			if (bStopped || bDone || (bThere && Age >= LeastS) || (Still > 5.0 && !bThere))
			{
				Found = bThere && !bStopped ? Of.BestFrom(Ahead, Before) : -1;
				Now = Found >= 0 ? Phase::Arrive : Phase::Up;
				Age = 0.0;
				Out.bArrived = true;
				Out.Which = Found;
				if (Found >= 0) Of.See(Found, FoundAt + Before);
				if (bThere && Found != Ahead && !bStopped) Of.See(Ahead, FoundAt);
			}
			break;
		}
		case Phase::Arrive:
			Out.Battle = std::min(Most, Battle + Real * Plain);
			if (Age >= ArriveS || bStopped)
			{
				Now = Phase::Up;
				Age = 0.0;
			}
			break;
		case Phase::Up:
			Out.Battle = std::min(std::max(Battle, Rec.bOver ? Rec.End : Rec.Fought - 1.0), Battle + Real * Plain);
			if (Age >= UpS) Now = Phase::Off;
			break;
		case Phase::Off:
			break;
		}
		return Out;
	}

	void Skip::Quickly(double Real, double Battle, const LandFeed::Recording& Rec, Book& Of, Frame& Out)
	{
		if (!bPassing)
		{
			// (the scout is still out: he is stopped, or no longer waited for, and the quiet is run fast as without him)
			if (bStopped)
			{
				Now = Phase::Up;
				Age = 0.0;
				Out.bArrived = true;
			}
			else if (Age > ScoutS)
			{
				bQuick = false;
				Age = 0.0;
			}
			return;
		}
		// The map runs over what the rules have fought since, never past them.
		const double End = GoalAt - Before;
		if (Rec.Fought > SetOut + 1.0)
		{
			SweepAge += Real;
			const double U = std::clamp(SweepAge / SweepS, 0.0, 1.0), Most = (End - Began) / SweepS * 2.5 * Real;
			Sweep = std::max(Sweep, std::min({ Began + (End - Began) * U * U * (3.0 - 2.0 * U), Rec.Fought, Sweep + Most }));
		}
		Still = Rec.Fought > LastFought + 1e-6 ? 0.0 : Still + Real;
		LastFought = Rec.Fought;
		// (rules that have put a question to him, whether to fight on after an army has broken, wait for his answer)
		const bool bStood = Rec.bOver || Rec.Fought >= GoalAt + 0.1 || Rec.After == 1;
		if (!(bStood && Sweep >= End - 1e-6) && Still <= RulesS) return;
		// There: the clock goes over all of it in this one frame. (rules that never came so far are the scene's to deal with)
		const int Ahead = Of.Next(Battle);
		FoundAt = Ahead >= 0 ? Of.All()[static_cast<size_t>(Ahead)].T : -1.0;
		const bool bThere = bStood && Ahead >= 0 && FoundAt <= GoalAt + Before;
		Out.Battle = std::clamp(bThere ? FoundAt - Before : End, Battle, std::max(Battle, Rec.bOver ? Rec.End : Rec.Fought - 0.5));
		Out.bJumped = Out.Battle > Battle + 1e-6;
		Out.bArrived = true;
		Out.Which = Found = bThere ? Of.BestFrom(Ahead, Before) : -1;
		if (Found >= 0) Of.See(Found, FoundAt + Before);
		if (Found >= 0 && Found != Ahead) Of.See(Ahead, FoundAt);
		Now = Found >= 0 ? Phase::Arrive : Phase::Up;
		Age = 0.0;
	}

	double Skip::AheadOf(double Battle) const
	{
		if (Now != Phase::Down && Now != Phase::Under) return LeadAfter;
		// (the quick way: no further while the scout is out; then up to the moment he found, the men drawn on the last of it)
		if (bQuick) return bPassing ? std::max(LeadAfter, GoalAt + 0.5 - Battle) : LeadAfter;
		return FoundAt >= 0.0 ? std::clamp(FoundAt + 0.5 - Battle, LeadAfter, Lead) : Lead;
	}

	double Skip::Cover() const
	{
		switch (Now)
		{
		case Phase::Down: return std::clamp(Age / DownS, 0.0, 1.0);
		case Phase::Under:
		case Phase::Arrive: return 1.0;
		case Phase::Up: return std::clamp(1.0 - Age / UpS, 0.0, 1.0);
		case Phase::Off: break;
		}
		return 0.0;
	}

	std::string Plate(const Moment& M, const LandFeed::Recording* Rec)
	{
		std::string Words = M.Words;
		// (a regiment is named as its sign on the field names it, without its division: "German Panzer-Regiment 36, 12th
		// Panzer breaks and runs" was half the screen wide, and lay over the messages)
		if (Rec && Words.find(", ") != std::string::npos)
		{
			for (const LandFeed::Block& B : Rec->Blocks)
			{
				const size_t At = B.Short.empty() || B.Name.find(", ") == std::string::npos ? std::string::npos : Words.find(B.Name);
				if (At != std::string::npos) Words.replace(At, B.Name.size(), B.Short);
			}
		}
		while (!Words.empty() && (Words.back() == '.' || Words.back() == ' ')) Words.pop_back();
		return Capitals(Words);
	}

	std::string Heading(const LandFeed::Recording& Rec, const Book& Of, const Skip& Pass, double Battle)
	{
		const int Came = Pass.IsArriving() ? Pass.CameTo() : -1;
		if (Came >= 0 && Came < static_cast<int>(Of.All().size())) return Plate(Of.All()[static_cast<size_t>(Came)], &Rec);
		const LandFeed::View* V = Rec.ViewAt(Battle);
		// (nobody has met yet: the armies close; else the fight goes on)
		return V && Rec.Contact >= 0.0 && Battle >= Rec.Contact ? "THE FIGHT GOES ON" : "THE ARMIES CLOSE IN";
	}
}
