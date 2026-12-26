#include "Battle/LandFold.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace LandFold
{
	namespace
	{
		/** The clear strip between two names, each way; negative where they lie over each other. */
		double Between(const Unit& A, const Unit& B)
		{
			const double AcrossGap = std::max(A.X, B.X) - std::min(A.X + A.W, B.X + B.W);
			const double DownGap = std::max(A.Y, B.Y) - std::min(A.Y + A.H, B.Y + B.H);
			return std::max(AcrossGap, DownGap);
		}

		/** How far a name lies over each edge of the field (negative: that far inside it): left, right, top, bottom. */
		void Over(const Unit& U, const Box& Field, double Out[4])
		{
			Out[0] = Field.L - U.X;
			Out[1] = U.X + U.W - Field.R;
			Out[2] = Field.T - U.Y;
			Out[3] = U.Y + U.H - Field.B;
		}

		const Where Edges[4] = { Where::Left, Where::Right, Where::Top, Where::Bottom };

		/** On the field, or beyond which edge: the one it lies furthest over. Was: where it stood under a corps' name last
		 * time, which it leaves only once it is well inside. */
		Where Stands(const Unit& U, const Box& Field, const Where* Was, double Inside)
		{
			double Out[4];
			Over(U, Field, Out);
			int Most = 0;
			for (int K = 1; K < 4; ++K)
			{
				if (Out[K] > Out[Most]) Most = K;
			}
			if (Out[Most] > 0.5)
			{
				return Edges[Most];
			}
			if (Was && *Was != Where::Field)
			{
				const int K = static_cast<int>(*Was) - 1;
				if (Out[K] > -Inside)
				{
					return *Was;
				}
			}
			return Where::Field;
		}
	}

	std::string Brief(const std::string& Parent)
	{
		std::string Out = Parent;
		const size_t Bracket = Out.find(" (");
		if (Bracket != std::string::npos && Bracket > 0)
		{
			Out.erase(Bracket);
		}
		const size_t Colon = Out.rfind(": ");
		if (Colon != std::string::npos && Colon + 2 < Out.size())
		{
			Out.erase(0, Colon + 2);
		}
		return Out.empty() ? Parent : Out;
	}

	void Book::Reset()
	{
		Folded.clear();
		Of.clear();
		Was.clear();
		Under.clear();
		Ids.clear();
	}

	int Book::CorpsOf(int Block) const
	{
		const auto It = Of.find(Block);
		return It == Of.end() ? -1 : It->second;
	}

	int Book::IdOf(const std::string& Key)
	{
		const auto It = Ids.find(Key);
		if (It != Ids.end())
		{
			return It->second;
		}
		const int Id = -2 - static_cast<int>(Ids.size());
		Ids[Key] = Id;
		return Id;
	}

	/** What sets the runners of a corps apart from the rest of it in the book: no corps is called so. */
	static const char* const Running = "\nruns";

	const std::vector<Corps>& Book::Fold(const std::vector<Unit>& Units, const Box& Field, const How& By)
	{
		Folded.clear();
		Of.clear();
		std::unordered_map<int, Where> Now;
		std::unordered_map<int, int> NowUnder;
		for (int Side = 0; Side < 2; ++Side)
		{
			const bool bMine = Side == 0;
			const int Count = static_cast<int>(std::count_if(Units.begin(), Units.end(), [bMine](const Unit& U) { return U.bMine == bMine; }));
			if (Count < By.BigFrom)
			{
				continue;
			}
			// (each corps' units that may go under its name, in the order given; the corps in the order of their first)
			std::vector<std::string> Names;
			std::map<std::string, std::vector<size_t>> Its;
			for (size_t K = 0; K < Units.size(); ++K)
			{
				const Unit& U = Units[K];
				if (U.bMine != bMine || U.bOwn || U.Parent.empty())
				{
					continue;
				}
				// (those of a broken army that run, apart from the rest of their corps)
				const std::string Key = U.bRuns ? U.Parent + Running : U.Parent;
				if (Its.find(Key) == Its.end())
				{
					Names.push_back(Key);
				}
				Its[Key].push_back(K);
			}
			for (const std::string& Name : Names)
			{
				const std::vector<size_t>& Of_ = Its[Name];
				const size_t N = Of_.size();
				std::vector<Where> At(N);
				for (size_t K = 0; K < N; ++K)
				{
					const auto Before = Was.find(Units[Of_[K]].Block);
					At[K] = Stands(Units[Of_[K]], Field, Before == Was.end() ? nullptr : &Before->second, By.Inside);
				}
				// (those beyond one edge, the same way along it, are one knot, with those round the corner from them; on
				// the field, those whose names touch, and those that touch them)
				std::vector<size_t> Knot(N);
				std::iota(Knot.begin(), Knot.end(), size_t(0));
				auto Root = [&Knot](size_t K) { while (Knot[K] != K) { K = Knot[K] = Knot[Knot[K]]; } return K; };
				for (size_t A = 0; A < N; ++A)
				{
					for (size_t B = A + 1; B < N; ++B)
					{
						const Unit& UA = Units[Of_[A]];
						const Unit& UB = Units[Of_[B]];
						bool bJoin = false;
						if (At[A] != Where::Field && At[B] != Where::Field)
						{
							// (how far from each other their names would be pinned at the edges: along one edge, or round the
							// corner of two)
							const double AX = std::clamp(UA.X, Field.L, std::max(Field.L, Field.R - UA.W)) + UA.W * 0.5, AY = std::clamp(UA.Y, Field.T, std::max(Field.T, Field.B - UA.H)) + UA.H * 0.5;
							const double BX = std::clamp(UB.X, Field.L, std::max(Field.L, Field.R - UB.W)) + UB.W * 0.5, BY = std::clamp(UB.Y, Field.T, std::max(Field.T, Field.B - UB.H)) + UB.H * 0.5;
							const double Far = std::max(std::fabs(AX - BX), std::fabs(AY - BY));
							if (At[A] == At[B])
							{
								const auto UnderA = Under.find(UA.Block), UnderB = Under.find(UB.Block);
								const bool bTogether = UnderA != Under.end() && UnderB != Under.end() && UnderA->second == UnderB->second;
								bJoin = Far < (bTogether ? By.AlongApart : By.Along);
							}
							else
							{
								bJoin = Far < By.Corner;
							}
						}
						if (At[A] == Where::Field && At[B] == Where::Field)
						{
							const auto WasA = Was.find(UA.Block), WasB = Was.find(UB.Block);
							const bool bWere = WasA != Was.end() && WasB != Was.end() && WasA->second == Where::Field && WasB->second == Where::Field;
							bJoin = Between(UA, UB) < (bWere ? By.Apart : By.Near);
						}
						if (bJoin)
						{
							const size_t RA = Root(A), RB = Root(B);
							// (the earlier unit's knot keeps its number)
							Knot[std::max(RA, RB)] = std::min(RA, RB);
						}
					}
				}
				// (how many plates of this corps stand at each edge so far)
				int AtEdge[5] = { 0, 0, 0, 0, 0 };
				for (size_t First = 0; First < N; ++First)
				{
					if (Root(First) != First)
					{
						continue;
					}
					// (those of the knot he holds, when he does not hold them all, stand under their own names)
					std::vector<size_t> In;
					size_t Held = 0;
					for (size_t K = First; K < N; ++K)
					{
						if (Root(K) == First)
						{
							In.push_back(K);
							Held += Units[Of_[K]].bChosen ? 1 : 0;
						}
					}
					if (Held > 0 && Held < In.size())
					{
						In.erase(std::remove_if(In.begin(), In.end(), [&](size_t K) { return Units[Of_[K]].bChosen; }), In.end());
						Held = 0;
					}
					if (In.size() < 2)
					{
						continue;
					}
					Corps One;
					One.Parent = Units[Of_[In[0]]].Parent;
					One.bRuns = Units[Of_[In[0]]].bRuns;
					One.bMine = bMine;
					One.At = At[First];
					One.bChosen = Held == In.size();
					One.bTeams = true;
					int Least = Units[Of_[In[0]]].Block;
					for (const size_t K : In)
					{
						const Unit& U = Units[Of_[K]];
						One.Blocks.push_back(U.Block);
						One.X += U.X + U.W * 0.5;
						One.Y += U.Y + U.H * 0.5;
						One.bTeams = One.bTeams && U.bTeam;
						Least = std::min(Least, U.Block);
						Of[U.Block] = static_cast<int>(Folded.size());
						Now[U.Block] = One.At;
					}
					One.X /= static_cast<double>(In.size());
					One.Y /= static_cast<double>(In.size());
					// (its number: by its corps, its side and its edge, and at an edge where the corps has two plates, by
					// which of them it is; on the field, where a corps may stand in several knots, by its lowest unit)
					const int Nth = AtEdge[static_cast<int>(One.At)]++;
					One.Id = IdOf((bMine ? "m|" : "e|") + Name + "|" + (One.At == Where::Field ? "f" + std::to_string(Least) : std::to_string(static_cast<int>(One.At)) + (Nth > 0 ? "+" + std::to_string(Nth) : std::string())));
					for (const int Block : One.Blocks)
					{
						NowUnder[Block] = One.Id;
					}
					Folded.push_back(One);
				}
			}
		}
		Was = Now;
		Under = NowUnder;
		return Folded;
	}
}
