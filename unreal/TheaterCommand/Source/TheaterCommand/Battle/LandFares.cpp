#include "Battle/LandFares.h"

#include <algorithm>
#include <cmath>

namespace LandFares
{
	namespace
	{
		/** Below this much heart a unit runs (the rules' LAND.nerve.rout), and what is always left to lose: nothing divides
		 * by nothing. */
		constexpr double Runs = 0.2, Grain = 0.02;
		/** The least a span is taken to cost a unit: one nobody hits holds out long, never for ever. */
		constexpr double LeastLost = 0.004;

		const LandFeed::Unit* UnitIn(const LandFeed::View& V, int Block)
		{
			for (const LandFeed::Unit& U : V.Units)
			{
				if (U.Id == Block) return &U;
			}
			return nullptr;
		}

		bool Fights(const LandFeed::Unit& U)
		{
			return U.State == "steady" || U.State == "wavering";
		}

		/** A division or a regiment in the line: guns, forts and the support teams fire from where they stand, and no word
		 * on who is winning fits them. */
		bool InLine(const LandFeed::Recording& Rec, int Block)
		{
			const LandFeed::Block* B = Rec.BlockOf(Block);
			return B && B->Kind != "art" && B->Kind != "fort" && B->Team.empty();
		}
	}

	double Lead(double Heart, double Lost, double Foe, double FoeLost)
	{
		auto Lasts = [](double Now, double Cost) { return std::max(Grain, Now - Runs + Grain) / (std::max(0.0, Cost) + LeastLost); };
		return std::log(Lasts(Heart, Lost) / Lasts(Foe, FoeLost));
	}

	void Book::Read(const LandFeed::Recording& Rec)
	{
		if (Rec.Views.size() < ViewsRead || Rec.Fought < ReadTo - 1e-6)
		{
			*this = Book();
		}
		ReadTo = Rec.Fought;
		if (!Rec.bLive || Rec.Me < 0 || Rec.bSetup)
		{
			return;
		}
		for (; ViewsRead < Rec.Views.size(); ++ViewsRead)
		{
			const LandFeed::View& V = Rec.Views[ViewsRead];
			Stand Now;
			Now.T = V.T;
			for (const LandFeed::Unit& U : V.Units)
			{
				if (U.Side != Rec.Me || !Fights(U) || !InLine(Rec, U.Id)) continue;
				const auto Seen = [&Rec](const LandFeed::Unit* Foe) { return Foe && Foe->Side != Rec.Me && Foe->bKnown && !Foe->bVague && Fights(*Foe); };
				// (what it was a view ago; a word that has only just been said stands, whoever it fires at in this very second)
				const Fare* Was = Stands.empty() ? nullptr : Of(U.Id, Stands.back().T);
				const LandFeed::Unit* E = Was && Was->Says != Word::Even && V.T - Was->Since < Book::Holds - 1e-6 ? UnitIn(V, Was->Foe) : nullptr;
				const bool bHeld = Seen(E);
				if (!bHeld)
				{
					if (U.Engaged < 0) continue;
					E = UnitIn(V, U.Engaged);
					if (!Seen(E)) continue;
				}
				// (back to the first view of the span in which both stood where he could see them)
				const LandFeed::Unit* UWas = nullptr;
				const LandFeed::Unit* EWas = nullptr;
				double Since = V.T;
				for (size_t K = ViewsRead; K-- > 0 && Rec.Views[K].T >= V.T - Book::Span - 1e-6;)
				{
					const LandFeed::Unit* A = UnitIn(Rec.Views[K], U.Id);
					const LandFeed::Unit* B = UnitIn(Rec.Views[K], E->Id);
					if (!A || !B || !B->bKnown) break;
					UWas = A;
					EWas = B;
					Since = Rec.Views[K].T;
				}
				Fare F;
				F.Unit = U.Id;
				F.Foe = E->Id;
				for (const LandFeed::Unit& Each : V.Units)
				{
					if (!Fights(Each) || !InLine(Rec, Each.Id)) continue;
					if (Each.Side != Rec.Me && Each.bKnown && Each.Engaged == U.Id) ++F.On;
					if (Each.Side == Rec.Me && Each.Id != U.Id && Each.Engaged == E->Id) ++F.With;
				}
				F.On = std::max(F.On, 1);
				F.Since = V.T;
				if (bHeld)
				{
					F.Says = Was->Says;
				}
				else if (UWas && V.T - Since >= Book::Least)
				{
					const double Scale = Book::Span / (V.T - Since);
					const double At = Lead(U.Mor, (UWas->Mor - U.Mor) * Scale, E->Mor, (EWas->Mor - E->Mor) * Scale);
					// (a word once said stands until the fight has come back)
					const bool bWas = Was && Was->Foe == F.Foe;
					F.Says = At >= Won - (bWas && Was->Says == Word::Winning ? Back : 0.0) ? Word::Winning
						: At <= Lost + (bWas && Was->Says == Word::Losing ? Back : 0.0) ? Word::Losing : Word::Even;
					if (F.Says == Word::Losing && !(Was && Was->Says == Word::Losing)) Bad.push_back({ V.T, U.Id });
				}
				if (Was && Was->Says == F.Says) F.Since = Was->Since;
				Now.Fights.push_back(F);
			}
			Stands.push_back(std::move(Now));
		}
	}

	const Fare* Book::Of(int Unit, double Battle) const
	{
		const auto At = std::upper_bound(Stands.begin(), Stands.end(), Battle + 1e-6, [](double T, const Stand& Each) { return T < Each.T; });
		if (At == Stands.begin()) return nullptr;
		for (const Fare& F : (At - 1)->Fights)
		{
			if (F.Unit == Unit) return &F;
		}
		return nullptr;
	}

	void Book::Tell(LandMoments::Book& Moments, const LandFeed::Recording& Rec, double Battle)
	{
		for (; Told < Bad.size(); ++Told)
		{
			Moments.Losing(Rec, Bad[Told].T, Bad[Told].Unit);
		}
		std::vector<int> Over;
		for (const LandMoments::Moment& M : Moments.All())
		{
			if (M.What != LandMoments::Kind::Losing || M.bSeen || M.T > Battle) continue;
			const Fare* F = Of(M.Unit, Battle);
			if (!F || F->Says != Word::Losing) Over.push_back(M.Unit);
		}
		for (const int Unit : Over)
		{
			Moments.NotLosing(Unit, Battle);
		}
		// (hit from the side, and yet it holds its own or wins: no call for him. Of 82 such plates in eight battles 31 were of
		// units with WINNING on their card, and 5 of units that ran or were shaken within a minute; the land testers, 26
		// December 2026. Where it goes badly the word LOSING calls him)
		std::vector<int> Holding;
		for (const LandMoments::Moment& M : Moments.All())
		{
			if (M.What != LandMoments::Kind::Side || M.bSeen || M.T > Battle) continue;
			const Fare* F = Of(M.Unit, Battle);
			if (F && F->Says != Word::Losing) Holding.push_back(M.Unit);
		}
		for (const int Unit : Holding)
		{
			Moments.HoldsItsSide(Unit, Battle);
		}
	}

	const char* Name(Word Says)
	{
		return Says == Word::Winning ? "WINNING" : Says == Word::Losing ? "LOSING" : "";
	}

	std::string Sentence(const Fare& Of, const std::string& Foe, bool bShaken)
	{
		static const char* const Counts[] = { "No", "One", "Two", "Three", "Four", "Five", "Six" };
		const std::string Whom = Foe.empty() ? std::string("the enemy") : "the " + Foe;
		std::string Out = bShaken ? "Its fight is with " + Whom + (Of.Says == Word::Winning ? ", who are giving way too." : ".") : (Of.Says == Word::Winning ? "Winning its fight with " : Of.Says == Word::Losing ? "Losing its fight with " : "In an even fight with ") + Whom + ".";
		if (const int More = std::min(Of.On - 1, 6); More > 0)
		{
			Out += std::string(" ") + Counts[More] + (More == 1 ? " more enemy unit fires on it." : " more enemy units fire on it.");
		}
		if (const int Help = std::min(Of.With, 6); Help > 0)
		{
			Out += std::string(" ") + Counts[Help] + (Help == 1 ? " of your other units helps." : " of your other units help.");
		}
		return Out;
	}
}
