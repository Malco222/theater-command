#include "Battle/LandOdds.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace LandOdds
{
	bool Parse(const std::string& Note, Read& Out)
	{
		char Name[16] = { 0 };
		Read R;
		if (std::sscanf(Note.c_str(), "%15s %lf %d %d", Name, &R.Price, &R.Near, &R.Ahead) != 4 || !(R.Price > 0.0) || R.Near < 0 || R.Ahead < 0)
		{
			return false;
		}
		const std::string Which = Name;
		if (Which == "good") R.Says = Word::Good;
		else if (Which == "even") R.Says = Word::Even;
		else if (Which == "costly") R.Says = Word::Costly;
		else if (Which == "dear") R.Says = Word::Dear;
		else return false;
		Out = R;
		return true;
	}

	const char* Head(const Read& R)
	{
		return R.Says == Word::Good ? "IN YOUR FAVOR" : R.Says == Word::Even ? "ABOUT EVEN" : R.Says == Word::Costly ? "COSTLY" : "A BAD TRADE";
	}

	std::string Trade(const Read& R)
	{
		if (R.Says == Word::Good) return "They should lose more than you do.";
		if (R.Says == Word::Even) return "You would lose about as many as they do.";
		// (by what was paid in 1,538 attacks where the rules named that price: 1.5 below 1.35, 2.0 from there to where A BAD
		// TRADE begins, 2.6 below 2.65 and 3.0 above)
		if (R.Says == Word::Costly) return R.Price < 1.35 ? "You would lose about three for every two of theirs." : "You would lose about two for each one of theirs.";
		return R.Price < 2.65 ? "You would lose more than two for each one of theirs." : "You would lose about three for each one of theirs.";
	}

	std::string Others(const Read& R)
	{
		if (R.Ahead > 0)
		{
			const std::string Way = R.Ahead == 1 ? "1 enemy unit stands in your way." : std::to_string(R.Ahead) + " enemy units stand in your way.";
			return R.Near > 0 ? Way + " " + std::to_string(R.Near) + " can fire on you there." : Way;
		}
		return R.Near <= 0 ? "No other enemy you have met can fire on you there." : R.Near == 1 ? "1 other enemy unit can fire on you there."
			: std::to_string(R.Near) + " other enemy units can fire on you there.";
	}

	Box Place(double X, double Y, double W, double H, const Box& Room, const std::vector<Box>& Taken)
	{
		// The four corners round the pointer first, then those moved to just under or beside each box taken.
		constexpr double Off = 16.0, Gap = 6.0;
		std::vector<double> Xs = { X + Off, X - Off - W }, Ys = { Y + Off, Y - Off - H };
		for (const Box& T : Taken)
		{
			Xs.push_back(T.Right + Gap);
			Ys.push_back(T.Bottom + Gap);
		}
		const auto Held = [](double At, double Low, double High) { return std::max(Low, std::min(At, High)); };
		const auto Meets = [](const Box& A, const Box& B) { return A.Left < B.Right && B.Left < A.Right && A.Top < B.Bottom && B.Top < A.Bottom; };
		const Box Hand = { X - Gap, Y - Gap, X + Gap, Y + Gap };
		const auto At = [&](double PX, double PY) {
			const double L = Held(PX, Room.Left, Room.Right - W), T = Held(PY, Room.Top, Room.Bottom - H);
			return Box{ L, T, L + W, T + H };
		};
		Box Best = At(Xs[0], Ys[0]);
		if (Meets(Best, Hand))
		{
			Best = At(Xs[0], Ys[1]);
		}
		double Least = 1.0e18;
		for (size_t I = 0; I < Xs.size(); ++I)
		{
			for (size_t K = 0; K < Ys.size(); ++K)
			{
				const Box Here = At(Xs[I], Ys[K]);
				if (Meets(Here, Hand) || std::any_of(Taken.begin(), Taken.end(), [&](const Box& T) { return Meets(Here, T); }))
				{
					continue;
				}
				// (how far the pointer is from the plate's nearest edge; the corners round the pointer before all others, the
				// right before the left and under it before over it)
				const double Dx = std::max({ Here.Left - X, X - Here.Right, 0.0 }), Dy = std::max({ Here.Top - Y, Y - Here.Bottom, 0.0 });
				const double Far = I < 2 && K < 2 ? static_cast<double>(I + 2 * K) - 4.0 : std::hypot(Dx, Dy);
				if (Far < Least)
				{
					Least = Far;
					Best = Here;
				}
			}
		}
		return Best;
	}

	bool Desk::Ask(const std::vector<int>& Hand, int Foe, double Real, std::string& OutArguments)
	{
		std::string Wanted;
		if (Foe >= 0 && !Hand.empty())
		{
			Wanted = "[[";
			for (size_t K = 0; K < Hand.size(); ++K)
			{
				Wanted += (K ? "," : "") + std::to_string(Hand[K]);
			}
			Wanted += "]," + std::to_string(Foe) + "]";
		}
		if (Wanted != Asked)
		{
			// (another pair: what was said of the last one goes at once)
			Asked = Wanted;
			AskedAt = -1.0e9;
			bRead = false;
		}
		if (Asked.empty() || Real - AskedAt < Again)
		{
			return false;
		}
		AskedAt = Real;
		OutArguments = Asked;
		return true;
	}

	void Desk::Take(const std::string& Arguments, const std::string& Note)
	{
		if (Arguments == Asked && !Asked.empty())
		{
			bRead = Parse(Note, Last);
		}
	}

	Ledger::Pair Ledger::PairOf(std::vector<int> Hand, int Foe)
	{
		std::sort(Hand.begin(), Hand.end());
		return { std::move(Hand), Foe };
	}

	void Ledger::Took(const std::vector<int>& Hand, int Foe, const Read* Said, double Battle)
	{
		if (Hand.empty() || Foe < 0)
		{
			return;
		}
		const auto [It, bNew] = Attacks.try_emplace(PairOf(Hand, Foe));
		Attack& One = It->second;
		if (bNew) One.At = Battle;
		if (Said && !One.bTold)
		{
			One.bTold = true;
			One.Said = Said->Says;
		}
	}

	void Ledger::Heard(const std::vector<int>& Hand, int Foe, const Read& Said)
	{
		const auto It = Attacks.find(PairOf(Hand, Foe));
		if (It != Attacks.end() && !It->second.bTold)
		{
			It->second.bTold = true;
			It->second.Said = Said.Says;
		}
	}

	int Ledger::Sent(const Went& Met) const
	{
		return static_cast<int>(std::count_if(Attacks.begin(), Attacks.end(), [&Met](const auto& One) {
			return !Met || Met(One.first.first, One.first.second, One.second.At);
		}));
	}

	int Ledger::Bad(const Went& Met) const
	{
		return static_cast<int>(std::count_if(Attacks.begin(), Attacks.end(), [&Met](const auto& One) {
			return One.second.bTold && (One.second.Said == Word::Costly || One.second.Said == Word::Dear) && (!Met || Met(One.first.first, One.first.second, One.second.At));
		}));
	}
}
