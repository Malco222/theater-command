#include "Battle/LandHudWords.h"

#include "Battle/LandDesk.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <unordered_map>

namespace LandHudWords
{
	namespace
	{
		std::string ClockOf(double Seconds)
		{
			const int Whole = std::max(0, static_cast<int>(std::ceil(Seconds - 1e-6)));
			char Buffer[24];
			std::snprintf(Buffer, sizeof(Buffer), "%d:%02d", Whole / 60, Whole % 60);
			return Buffer;
		}

		/** What several units of a kind are told to be doing: after "5 of your units" or "5 enemy units". Weight: how much
		 * the news matters where there is not room for all of it (LandDesk::Line). */
		struct Kind
		{
			const char* What;
			const char* Do;
			int Weight;
		};
		constexpr Kind Kinds[] = {
			{ "contact", "are in action", 1 },
			{ "flanked", "are hit from the side or from behind", 1 },
			{ "wavering", "are shaken", 1 },
			{ "routing", "break and run", 2 },
			{ "rallied", "have rallied", 1 },
			{ "gone", "have fled the field", 2 },
			{ "withdrawn", "have fallen back out of the battle", 1 },
			{ "land:found", "have left cover and can be seen", 1 },
			{ "land:hidden", "are out of the enemy's sight", 0 },
			{ "land:smoke", "lay smoke screens", 0 },
			{ "land:bearers", "carry back their wounded", 0 },
			{ "land:wire", "have telephone lines cut", 0 },
			{ "land:mend", "have their telephone lines mended", 0 },
			{ "land:cut", "cut gaps through the hedges", 0 },
			{ "land:lane", "flatten ways through the hedges", 0 } };

		const Kind* KindOf(const std::string& What)
		{
			for (const Kind& One : Kinds)
			{
				if (What == One.What) return &One;
			}
			return nullptr;
		}

		/** How much a dispatch matters: its kind's weight, more for a unit of his own that is shaken (help still helps then),
		 * and above all else a whole army that nears its end or breaks, and an army that falls back or gives chase. */
		int WeightOf(const Kind* Is, const std::string& What, bool bMine)
		{
			if (What == "nearBreak" || What == "broken" || What == "land:fallBack" || What == "land:pursuit") return 3;
			if (What == "land:late" || What == "land:relieved" || (What == "wavering" && bMine)) return 2;
			return Is ? Is->Weight : 1;
		}
	}

	std::string Aim::Line() const
	{
		return Task.empty() || Time.empty() ? Task : Task + "  \xC2\xB7  " + Time;
	}

	bool ComingApart(const LandFeed::Recording& Rec, double Battle)
	{
		// (the rules may know of the break some seconds before his picture shows it: until then his army is still coming apart)
		if (Rec.Me < 0 || (Rec.After != 0 && Battle >= Rec.AfterAt - 1e-6))
		{
			return false;
		}
		for (const LandFeed::Event& E : Rec.Events)
		{
			if (E.What == "land:cracks" && E.T <= Battle && LandFeed::SideOf(E.Side) == Rec.Me) return true;
		}
		return false;
	}

	Aim AimAt(const LandFeed::Recording& Rec, double Battle, bool bFallingBack, double BreakOwn, double BreakEnemy)
	{
		Aim Out;
		if (!Rec.bLive || Rec.Me < 0) return Out;
		if (Rec.bOver && Battle >= Rec.End - 1e-6)
		{
			const int Winner = LandFeed::SideOf(Rec.Result.Winner);
			if (Winner < 0) return Out;
			const bool bMine = Winner == Rec.Me, bAttackLost = Winner == 1;
			const std::string& How = Rec.Result.How;
			Out.Won = bMine ? 1 : -1;
			Out.Time = bMine ? "THE FIELD IS YOURS" : "THE FIELD IS THEIRS";
			if (How == "time") Out.Task = "THE DAY IS OVER";
			else if (How == "withdrew") Out.Task = bMine ? "THEIR ARMY HAS WITHDRAWN" : "YOUR ARMY HAS WITHDRAWN";
			else if (How == "spent" && bAttackLost) Out.Task = bMine ? "THEIR ATTACK IS CALLED OFF" : "YOUR ATTACK CAN'T GO ON";
			else if (How == "spent") Out.Task = bMine ? "THEIR ARMY GIVES UP THE GROUND" : "YOUR ARMY GIVES UP THE GROUND";
			else if (How == "rout" || How == "destroyed") Out.Task = bMine ? "THEIR ARMY HAS BROKEN" : "YOUR ARMY HAS BROKEN";
			else Out.Task = "THE BATTLE IS DECIDED"; // (a day the staff fought out: "objective")
			return Out;
		}
		if (Rec.After > 0 && Battle >= Rec.AfterAt - 1e-6)
		{
			const bool bTheirs = Rec.AfterWinner == Rec.Me;
			if (!WasSpent(Rec)) Out.Task = bTheirs ? "THEIR ARMY HAS BROKEN" : "YOUR ARMY HAS BROKEN";
			else if (Rec.AfterBroke == 0) Out.Task = bTheirs ? "THEIR ATTACK IS CALLED OFF" : "YOUR ATTACK CAN'T GO ON"; // (he called nothing off)
			else Out.Task = bTheirs ? "THEIR ARMY GIVES UP THE GROUND" : "YOUR ARMY GIVES UP THE GROUND";
			return Out;
		}
		if (bFallingBack)
		{
			Out.Task = "YOUR ARMY IS FALLING BACK";
			return Out;
		}
		Out.Task = Rec.Me == 0 ? "BREAK THEIR ARMY" : "HOLD YOUR GROUND";
		if (Rec.Limit > 0.0)
		{
			const double Left = std::max(0.0, Rec.Limit - (Rec.bSetup ? 0.0 : Battle));
			Out.Time = Rec.bSetup ? (Rec.Me == 0 ? "IN " : "FOR ") + ClockOf(Left) : ClockOf(Left) + " LEFT";
			Out.bLast = !Rec.bSetup && Left <= 60.0;
		}
		// (an army at its breaking point comes apart unit by unit before it gives up, the rule `cracks`: NEAR BREAKING was
		// still said while they ran one after another; the land testers, 26 December 2026)
		int Apart = -1;
		for (const LandFeed::Event& E : Rec.Events)
		{
			if (E.What == "land:cracks" && E.T <= Battle) Apart = LandFeed::SideOf(E.Side);
		}
		if (Apart >= 0)
		{
			Out.bNear = Apart == Rec.Me;
			Out.bTheirsNear = !Out.bNear;
			Out.Task = Out.bNear ? "YOUR ARMY IS COMING APART" : "THEIR ARMY IS COMING APART";
		}
		else if (!Rec.bSetup && (BreakOwn >= NearAt || BreakEnemy >= NearAt))
		{
			Out.bNear = BreakOwn >= NearAt;
			Out.bTheirsNear = BreakEnemy >= NearAt;
			std::string Why;
			for (auto E = Rec.Events.rbegin(); E != Rec.Events.rend() && Why.empty(); ++E)
			{
				if (E->What == "nearBreak" && E->T <= Battle && LandFeed::SideOf(E->Side) == Rec.Me) Why = E->Nearer == "worn" ? "HEAVY LOSSES: " : E->Nearer == "running" ? "UNITS RUNNING: " : " ";
			}
			if (Why == " ") Why.clear();
			Out.Task = !Out.bNear ? "THEIR ARMY IS NEAR BREAKING" : Out.bTheirsNear ? "BOTH ARMIES ARE NEAR BREAKING" : Why + "YOUR ARMY IS NEAR BREAKING";
		}
		return Out;
	}

	Chances BackChances(double BreakOwn, double BreakEnemy, bool bAttacks)
	{
		// (the enemy's bar is shown him up to 0.95 and no further until it breaks: the mask, sim.ts shownBar)
		const double Own = std::clamp(BreakOwn, 0.0, 1.0), Enemy = std::clamp(BreakEnemy, 0.0, 0.95);
		auto Of = [](double Z) { return 1.0 / (1.0 + std::exp(-Z)); };
		return { Of((bAttacks ? 3.3 : 1.9) - 12.8 * Own + 5.8 * Enemy), Of((bAttacks ? 0.2 : -0.4) - 5.8 * Own + 4.8 * Enemy) };
	}

	Odds BackOdds(double BreakOwn, double BreakEnemy, bool bAttacks)
	{
		const Chances Now = BackChances(BreakOwn, BreakEnemy, bAttacks);
		// (three of four, half, a quarter, hardly any: finer than that the count does not bear out)
		auto Step = [](double Share) { return Share >= 0.62 ? 3 : Share >= 0.38 ? 2 : Share >= 0.10 ? 1 : 0; };
		static const char* const Away[] = { "Hardly any army gets away.", "About one army in four gets away.", "About half of all armies get away.", "Most armies get away." };
		static const char* const Win[] = { "Hardly any army wins.", "About one army in five wins.", "About half of all armies win.", "Most armies win." };
		return { Away[Step(Now.Away)], BreakOwn < 0.2 ? "" : Win[Step(Now.Win)] };
	}

	bool WasSpent(const LandFeed::Recording& Rec)
	{
		for (auto E = Rec.Events.rbegin(); E != Rec.Events.rend(); ++E)
		{
			if (E->What == "broken" && LandFeed::SideOf(E->Side) == Rec.AfterBroke) return E->Broke == "worn";
		}
		return false;
	}

	std::string BreakHead(const LandFeed::Recording& Rec)
	{
		const std::string Who = Rec.AfterBrokeName.empty() ? "The enemy army" : Rec.AfterBrokeName;
		return Who + (!WasSpent(Rec) ? " has broken." : Rec.AfterBroke == 0 ? " calls off its attack." : " gives up the ground.");
	}

	std::vector<LandDesk::Line> Gather(const LandFeed::Recording& Rec, double Battle, size_t Most, const std::string& Told)
	{
		struct Group
		{
			const Kind* Is = nullptr;
			std::string What, Text;
			int Side = -1;
			double First = 0.0, Last = 0.0;
			std::vector<int> Units;
			/** What was said of each of them last. */
			std::vector<std::string> Said;
			int Weight = 1;
		};
		std::vector<Group> Groups;
		std::unordered_map<int, double> SideAt;
		// (every group from the battle's start, so that one never changes its members as the clock moves on)
		for (const LandFeed::Event& E : Rec.Events)
		{
			if (E.T > Battle) break;
			if (E.Text.empty() || E.What == "shell" || E.What == "end") continue;
			// (a line mended, or one of two cut, asks nothing of him)
			if (E.What == "land:mend" || (E.What == "land:wire" && E.Text.rfind("One of the ", 0) == 0)) continue;
			if (E.What == "flanked")
			{
				// (once an army has broken everybody's back is to somebody; before that a unit so hit is told of once a while:
				// half of all messages were this one, the screens' tester, 26 December 2026)
				if (Rec.After > 0 && E.T >= Rec.AfterAt) continue;
				const auto Was = SideAt.find(E.Unit);
				if (Was != SideAt.end() && E.T - Was->second < SideAgain) continue;
				SideAt[E.Unit] = E.T;
			}
			const Kind* Is = KindOf(E.What);
			const int Side = LandFeed::SideOf(E.Side);
			Group* Into = nullptr;
			if (Is && E.Unit >= 0)
			{
				for (auto It = Groups.rbegin(); It != Groups.rend() && E.T - It->First <= Together; ++It)
				{
					if (It->What == E.What && It->Side == Side)
					{
						Into = &*It;
						break;
					}
				}
			}
			if (!Into)
			{
				Groups.push_back({ Is, E.What, E.Text, Side, E.T, E.T, {}, {}, WeightOf(Is, E.What, Side == Rec.Me) });
				Into = &Groups.back();
			}
			Into->Last = E.T;
			Into->Text = E.Text;
			if (E.Unit < 0) continue;
			const auto Known = std::find(Into->Units.begin(), Into->Units.end(), E.Unit);
			if (Known == Into->Units.end())
			{
				Into->Units.push_back(E.Unit);
				Into->Said.push_back(E.Text);
			}
			else
			{
				Into->Said[static_cast<size_t>(Known - Into->Units.begin())] = E.Text;
			}
		}
		std::vector<Group> Up;
		for (Group& G : Groups)
		{
			if (Battle - G.Last > Stays) continue;
			// (those it is no longer true of are left out, LandDesk::Outlived; the line goes with the last of them)
			const size_t Had = G.Units.size();
			for (size_t K = Had; K-- > 0;)
			{
				if (!LandDesk::Outlived(Rec, G.What, G.Units[K], Battle)) continue;
				G.Units.erase(G.Units.begin() + static_cast<std::ptrdiff_t>(K));
				G.Said.erase(G.Said.begin() + static_cast<std::ptrdiff_t>(K));
			}
			if (Had > 0 && G.Units.empty()) continue;
			if (G.Units.size() < Had && G.Units.size() == 1) G.Text = G.Said.front();
			// (the plate with the key N says it)
			if (!Told.empty() && G.Units.size() <= 1 && G.Text == Told) continue;
			// (the same words are up already, a unit through two hedges one after the other: once, and new again)
			std::erase_if(Up, [&G](const Group& Each) { return Each.Units.size() <= 1 && G.Units.size() <= 1 && Each.Text == G.Text; });
			Up.push_back(std::move(G));
		}
		std::stable_sort(Up.begin(), Up.end(), [](const Group& A, const Group& B) { return A.Last < B.Last; });
		while (Up.size() > Most)
		{
			// (the first of the lightest: the oldest among equals)
			Up.erase(std::min_element(Up.begin(), Up.end(), [](const Group& A, const Group& B) { return A.Weight < B.Weight; }));
		}
		std::vector<LandDesk::Line> Out;
		for (const Group& G : Up)
		{
			LandDesk::Line L;
			L.T = G.Last;
			L.Side = G.Side;
			L.Age = std::clamp((Battle - G.Last) / Stays, 0.0, 1.0);
			L.Weight = G.Weight;
			// (the enemy's by number as well: they are told one by one today, so nothing new is given away)
			L.Text = G.Is && G.Units.size() > 1
				? std::to_string(G.Units.size()) + (G.Side == Rec.Me ? " of your units " : " enemy units ") + G.Is->Do + "."
				: G.Text;
			Out.push_back(L);
		}
		return Out;
	}

	std::vector<LandDesk::Line> Fit(const std::vector<LandDesk::Line>& Lines, const std::vector<int>& Rows, int Most)
	{
		std::vector<size_t> Order(Lines.size());
		for (size_t K = 0; K < Order.size(); ++K) Order[K] = Order.size() - 1 - K;
		std::stable_sort(Order.begin(), Order.end(), [&Lines](size_t A, size_t B) { return Lines[A].Weight > Lines[B].Weight; });
		std::vector<bool> Kept(Lines.size(), false);
		int Taken = 0;
		for (const size_t K : Order)
		{
			const int Needs = K < Rows.size() ? std::max(1, Rows[K]) : 1;
			if (Taken > 0 && Taken + Needs > Most) continue;
			Kept[K] = true;
			Taken += Needs;
		}
		std::vector<LandDesk::Line> Out;
		for (size_t K = 0; K < Lines.size(); ++K)
		{
			if (Kept[K]) Out.push_back(Lines[K]);
		}
		return Out;
	}

	Roll RollOf(const Day& Of, size_t Room)
	{
		Roll Out;
		for (size_t K = 0; K < Of.Units.size(); ++K) Out.Units.push_back(K);
		// (where the rows have room for all of them, one word is still no news 38 times over: an army sent back whole filled the
		// card from top to bottom with FELL BACK; the land testers, SCREENS7-4. Up to eight of a word have a row each)
		std::map<std::string, size_t> Same;
		for (const DayUnit& Each : Of.Units)
		{
			if (!Each.bBest && (!Each.bStory || Each.Word == "FLED")) ++Same[Each.Word];
		}
		const bool bAlike = std::any_of(Same.begin(), Same.end(), [](const auto& Each) { return Each.second > 8; });
		if (Out.Units.size() <= Room && !bAlike) return Out;
		const auto Kept = [&Of](size_t K) { return Of.Units[K].Came > 0.0 ? Of.Units[K].Left / Of.Units[K].Came : 1.0; };
		std::stable_sort(Out.Units.begin(), Out.Units.end(), [&Of, &Kept](size_t A, size_t B)
		{
			const DayUnit& One = Of.Units[A];
			const DayUnit& Two = Of.Units[B];
			if (One.bBest != Two.bBest) return One.bBest;
			if (One.bStory != Two.bStory) return One.bStory;
			return One.bStory && Kept(A) < Kept(B);
		});
		// (an army that came apart is no story of each of its units: 24 rows of FLED, one under the other, on the card of a
		// lost day; the land testers, 26 December 2026. The worst hit of them are named, and the others counted)
		constexpr size_t FledTold = 6;
		const auto Fled = [&Of](size_t K) { return Of.Units[K].Word == "FLED" && !Of.Units[K].bBest; };
		size_t Ran = 0;
		const auto Counted = std::stable_partition(Out.Units.begin(), Out.Units.end(), [&](size_t K) { return !Fled(K) || ++Ran <= FledTold; });
		const size_t Named = static_cast<size_t>(Counted - Out.Units.begin());
		// (one with no story only where it did the most: the others are counted)
		size_t Tell = 0;
		while (Tell < std::min(Room, Named) && (Of.Units[Out.Units[Tell]].bStory || Of.Units[Out.Units[Tell]].bBest)) ++Tell;
		const size_t Others = Of.Units.size() - Tell;
		if (Tell < Named && Of.Units[Out.Units[Tell]].bStory) Out.Rest = std::to_string(Others) + " more came off better than these.";
		else
		{
			struct Fate
			{
				const char* Word;
				const char* One;
				const char* More;
			};
			static constexpr Fate Fates[] = {
				{ "FLED", "more fled", "more fled" },
				{ "NEVER FIRED", "never fired", "never fired" },
				{ "FELL BACK", "fell back in good order", "fell back in good order" },
				{ "STEADY", "was steady to the end", "were steady to the end" },
				{ "CAME TOO LATE", "came too late", "came too late" },
				{ "NEVER CAME UP", "never came up", "never came up" } };
			std::vector<std::pair<size_t, const Fate*>> Counts;
			for (const Fate& Each : Fates)
			{
				const size_t Many = static_cast<size_t>(std::count_if(Out.Units.begin() + static_cast<std::ptrdiff_t>(Tell), Out.Units.end(), [&Of, &Each](size_t K) { return Of.Units[K].Word == Each.Word; }));
				if (Many > 0) Counts.push_back({ Many, &Each });
			}
			for (const auto& [Many, Is] : Counts)
			{
				const std::string Who = Counts.size() > 1 ? std::to_string(Many) : Tell == 0 ? "All " + std::to_string(Many) : Many == 1 ? "The other one" : "The other " + std::to_string(Many);
				// ("The other 18 fled", and "18 more fled. 14 fell back in good order.")
				const std::string Fared = Many == 1 ? Is->One : Is->More;
				Out.Rest += (Out.Rest.empty() ? "" : " ") + Who + " " + (Counts.size() == 1 && Fared.rfind("more ", 0) == 0 ? Fared.substr(5) : Fared) + ".";
			}
		}
		Out.Units.resize(Tell);
		std::sort(Out.Units.begin(), Out.Units.end());
		return Out;
	}

	bool Met(const LandFeed::Recording& Rec, const std::vector<int>& Hand, int Foe, double Since)
	{
		return std::any_of(Rec.Views.begin(), Rec.Views.end(), [&](const LandFeed::View& V)
		{
			return V.T >= Since && std::any_of(V.Units.begin(), V.Units.end(), [&](const LandFeed::Unit& U)
			{
				return U.Engaged == Foe && std::find(Hand.begin(), Hand.end(), U.Id) != Hand.end();
			});
		});
	}

	bool TellsLossesOnly(const std::string& Line)
	{
		return Line.rfind("By the day's end, ", 0) == 0 || Line.rfind("In all, ", 0) == 0;
	}

	std::string Verdict(const std::string& Level, const Day& Of)
	{
		if (Level.empty()) return std::string();
		std::string Out = Level;
		// (as the campaign's card has it, where 1.5 of the enemy to each of his men make a great win a heroic one: eight wins
		// in a row were HEROIC on the field and "Decisive" on the map a moment later, the land testers, 26 December 2026)
		if (Out == "Heroic victory" && Of.bShow && Of.Men[1] < 1.5 * Of.Men[0]) Out = "Decisive victory";
		if (Out.rfind("Close ", 0) == 0)
		{
			// (the campaign's middle band, below two to one: 3,300 men lost against 24,500 was "a narrow victory" too)
			const bool bWon = Out == "Close victory";
			const double Winners = Of.MenLost[bWon ? 0 : 1], Losers = Of.MenLost[bWon ? 1 : 0];
			// (nor is one narrow that costs the loser more men, and twice the share of his army: 7,200 of 165,000 against
			// 13,400 of 105,000 whose army broke, at Algiers)
			const double WinnersAll = Of.Men[bWon ? 0 : 1], LosersAll = Of.Men[bWon ? 1 : 0];
			const bool bShare = LosersAll > 0.0 && Losers > Winners && Losers * WinnersAll >= 2.0 * Winners * LosersAll;
			const bool bClear = Of.bShow && Losers > 0.0 && (Losers >= 2.0 * Winners || bShare);
			Out = std::string(bClear ? "a " : "a narrow ") + Out.substr(6);
		}
		else
		{
			const char First = static_cast<char>(std::tolower(static_cast<unsigned char>(Out[0])));
			Out = std::string(std::string("aeiou").find(First) != std::string::npos ? "an " : "a ") + Out;
		}
		for (char& C : Out) C = static_cast<char>(std::toupper(static_cast<unsigned char>(C)));
		return Out;
	}

	Day DayOf(const LandFeed::Recording& Rec, int Attacks, int Against)
	{
		Day Out;
		if (!Rec.bLive || !Rec.bOver || Rec.Me < 0 || Rec.Me > 1 || Rec.Views.empty()) return Out;
		const int Me = Rec.Me;
		std::unordered_map<int, const LandFeed::Unit*> Last;
		for (const LandFeed::Unit& U : Rec.Views.back().Units) Last[U.Id] = &U;
		std::unordered_map<int, const LandFeed::Block*> Blocks;
		for (const LandFeed::Block& B : Rec.Blocks) Blocks[B.Id] = &B;
		// (the share of what each brought that is left: its men, as the rules count them, of those it came with. A corps of the
		// campaign may come worn: 41st Infantry, come to Bir Hakeim at 11 % and not a man lost there, was HARDEST HIT by its
		// strength alone; the land testers, 26 December 2026. A recording with no men in its views: by its strength)
		auto KeptOf = [&Blocks](const LandFeed::Unit& U)
		{
			const auto B = Blocks.find(U.Id);
			const double Kept = U.Men >= 0 && B != Blocks.end() && B->second->Men0 > 0 ? static_cast<double>(U.Men) / B->second->Men0 : U.Str;
			return std::clamp(Kept, 0.0, 1.0);
		};

		// ---- The losses: the men as the campaign's bill counts them, the tanks by what is left of each tank block. ----
		const int Lost[2] = { Rec.Result.MenAtt, Rec.Result.MenDef };
		int Tanks[2] = { 0, 0 }, Brought[2] = { 0, 0 };
		double Down[2] = { 0.0, 0.0 };
		for (const LandFeed::Block& B : Rec.Blocks)
		{
			const auto It = Last.find(B.Id);
			if (It == Last.end() || B.Side < 0 || B.Side > 1) continue;
			Brought[B.Side] += B.Men0;
			Tanks[B.Side] += B.Afv;
			Down[B.Side] += B.Afv * (1.0 - KeptOf(*It->second));
		}
		if (Brought[0] <= 0 || Brought[1] <= 0) return Out;
		for (int K = 0; K < 2; ++K)
		{
			const int Side = K == 0 ? Me : 1 - Me;
			Out.Men[K] = Brought[Side];
			Out.MenLost[K] = std::clamp(Lost[Side], 0, Brought[Side]);
			Out.Tanks[K] = Tanks[Side];
			Out.TanksLost[K] = static_cast<int>(std::lround(Down[Side]));
		}

		// ---- Who did the harm: each block's losses shared out over those whose rounds struck its men or tanks down. ----
		std::unordered_map<int, std::unordered_map<int, int>> Struck;
		std::unordered_map<int, int> Fired;
		for (const LandFeed::Round& R : Rec.Rounds)
		{
			if (R.By < 0) continue;
			++Fired[R.By];
			if (R.R == LandFeed::Result::Kill && R.On >= 0) ++Struck[R.On][R.By];
		}
		std::unordered_map<int, double> Harm;
		double AllHarm = 0.0;
		for (const auto& [On, By] : Struck)
		{
			const auto B = Blocks.find(On);
			const auto U = Last.find(On);
			if (B == Blocks.end() || U == Last.end() || B->second->Side == Me) continue;
			int Falls = 0;
			for (const auto& Each : By) Falls += Each.second;
			const double Cost = B->second->Men0 * (1.0 - KeptOf(*U->second));
			for (const auto& Each : By)
			{
				const double Part = Cost * Each.second / Falls;
				Harm[Each.first] += Part;
				AllHarm += Part;
			}
		}

		// ---- His units, in his cards' order. ----
		int Idle = 0;
		std::string FirstIdle;
		const DayUnit* Best = nullptr;
		const bool bLost = LandFeed::SideOf(Rec.Result.Winner) == 1 - Me && Rec.Result.How != "objective";
		double BestHarm = 0.0;
		size_t Worst = 0;
		double WorstLeft = 1.0;
		for (const LandFeed::Block& B : Rec.Blocks)
		{
			if (B.Side != Me || B.Kind == "hq" || B.Men0 <= 0) continue;
			const auto It = Last.find(B.Id);
			DayUnit Unit;
			Unit.Block = B.Id;
			Unit.Name = B.Short.empty() ? B.Name : B.Short;
			if (It == Last.end())
			{
				if (!B.bJoins) continue;
				Unit.Word = "NEVER CAME UP";
				Unit.bMarked = true;
				Out.Units.push_back(Unit);
				continue;
			}
			const std::string& State = It->second->State;
			const double Kept = KeptOf(*It->second);
			Unit.Left = std::clamp(It->second->Str, 0.0, 1.0);
			Unit.Came = Kept > 0.0 ? std::clamp(Unit.Left / Kept, Unit.Left, 1.0) : 1.0;
			Unit.bMarked = true;
			if (State == "routing" || State == "gone") Unit.Word = "FLED";
			else if (State == "withdrawn")
			{
				// (on a field given up they all got away in the end, sooner or later: only what is left of them is a story)
				Unit.Word = Kept < 0.25 ? "ALMOST GONE" : Kept < 0.5 ? "HARD HIT" : "FELL BACK";
				Unit.bMarked = Kept < 0.5 || !bLost;
			}
			else if (State == "wavering") Unit.Word = "SHAKEN";
			else if (Fired.find(B.Id) == Fired.end() && B.bJoins) Unit.Word = "CAME TOO LATE";
			else if (Fired.find(B.Id) == Fired.end())
			{
				Unit.Word = "NEVER FIRED";
				if (Idle++ == 0) FirstIdle = B.Name;
			}
			else
			{
				// (its nerve held; the word is of its strength too: eight units with a fifth of their men left read STEADY. On a
				// field given up nobody stayed: it got away in good order)
				Unit.Word = Kept < 0.25 ? "ALMOST GONE" : Kept < 0.5 ? "HARD HIT" : bLost ? "FELL BACK" : "STEADY";
				Unit.bMarked = Kept < 0.5;
			}
			Unit.bStory = Unit.Word == "FLED" || Unit.Word == "SHAKEN" || Unit.Word == "ALMOST GONE" || Unit.Word == "HARD HIT";
			if (Kept < WorstLeft)
			{
				WorstLeft = Kept;
				Worst = Out.Units.size();
			}
			Out.Units.push_back(Unit);
		}
		if (Out.Units.empty()) return Out;
		if (WorstLeft >= 0.5 && WorstLeft < 0.75 && (Out.Units[Worst].Word == "STEADY" || Out.Units[Worst].Word == "FELL BACK"))
		{
			Out.Units[Worst].Word = "HARDEST HIT";
			Out.Units[Worst].bMarked = Out.Units[Worst].bStory = true;
		}
		for (DayUnit& Unit : Out.Units)
		{
			const auto It = Harm.find(Unit.Block);
			if (It != Harm.end() && It->second > BestHarm)
			{
				BestHarm = It->second;
				Best = &Unit;
			}
		}
		if (Best && Out.Units.size() > 1 && AllHarm > 0.0)
		{
			const double Share = BestHarm / AllHarm;
			const int Per = static_cast<int>(std::lround(Share * 20.0)) * 5;
			const std::string Part = Share >= 0.6 ? "more than half" : Share >= 0.45 ? "about half" : Share >= 0.29 ? "about a third" : Share >= 0.22 ? "about a quarter" : "about " + std::to_string(std::max(5, Per)) + "%";
			Out.Best = Blocks.at(Best->Block)->Name + " did the most: " + Part + " of the harm your army did.";
			for (DayUnit& Unit : Out.Units) Unit.bBest = Unit.Block == Best->Block;
		}
		Out.bShow = true;

		// ---- One thing to do better, on a day lost or narrowly won. ----
		// (his units hit so while both armies still fought, each once: after the break everybody's back is to the enemy, and
		// "96 times" was half of it that)
		// (and only units he had led by then: "13 of your 38 units were hit from the side. Keep them side by side" was said to a
		// man who had given no order all day; the land testers, 26 December 2026)
		// (ALL FALL BACK, where he gave it: it puts every unit in his hand, so none is led by him from there on, and all of
		// them have their backs to the enemy; and how his army stood then)
		double Back = 1.0e9;
		Chances AtBack;
		for (const LandFeed::Event& E : Rec.Events)
		{
			if (E.What == "land:fallBack" && LandFeed::SideOf(E.Side) == Me) Back = std::min(Back, E.T);
		}
		std::unordered_map<int, double> Led;
		for (const LandFeed::View& V : Rec.Views)
		{
			if (V.T > Back) break;
			if (Back < 1.0e9) AtBack = Me == 0 ? BackChances(V.BreakingAtt, V.BreakingDef, true) : BackChances(V.BreakingDef, V.BreakingAtt, false);
			for (const LandFeed::Unit& U : V.Units)
			{
				if (U.Side == Me && U.bTaken) Led.emplace(U.Id, V.T);
			}
		}
		std::set<int> Flanked;
		for (const LandFeed::Event& E : Rec.Events)
		{
			if (E.What != "flanked" || LandFeed::SideOf(E.Side) != Me || E.Unit < 0 || E.T >= Back || (Rec.After > 0 && E.T >= Rec.AfterAt)) continue;
			const auto By = Led.find(E.Unit);
			if (By != Led.end() && E.T >= By->second) Flanked.insert(E.Unit);
		}
		const int Of = static_cast<int>(Led.size()), Hit = static_cast<int>(Flanked.size());
		const bool bWon = LandFeed::SideOf(Rec.Result.Winner) == Me;
		// (a day won by more than a hair needs no lesson: the card's own stamp decides, in the words of his side)
		if (Rec.Result.How == "withdrew" || (bWon && Verdict(LandDesk::LevelFor(Rec.Result.Level, Me), Out).rfind("A NARROW", 0) != 0)) return Out;
		if (!bWon && Back < 1.0e9 && AtBack.Away < 0.38)
		{
			Out.Tip = "Your army broke on its way back. ALL FALL BACK works early, while your army is hurt no worse than the enemy's.";
		}
		else if (Led.empty() && Attacks == 0)
		{
			Out.Tip = "Your staff led every unit today. Click one of your units, then right-click where it should go, to lead it yourself.";
		}
		else if (Against >= 2 && Against * 3 >= Attacks)
		{
			// (test battles on the ten practice grounds, an order every 15 seconds as a new player might give them, won in 100:
			// defending 42 with none given, 44 with only attacks IN YOUR FAVOR, 18 with only COSTLY ones and BAD TRADES at enemies
			// more than 350 metres off; attacking 64, 65 and 45, those at any distance; 200 battles each, 65 of 100)
			const std::string Part = Against < Attacks ? std::to_string(Against) + " of your " + std::to_string(Attacks) + " attacks"
				: Against == 2 ? "both your attacks" : "all " + std::to_string(Against) + " of your attacks";
			const std::string Said = " where your pointer said COSTLY or A BAD TRADE. ";
			Out.Tip = Me == 1 ? "You held this ground, and " + Part + " went out" + Said + "Let the enemy come to you, and strike only where it says IN YOUR FAVOR."
				: Part + " went in" + Said + "Look for one where it says IN YOUR FAVOR.";
			Out.Tip[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(Out.Tip[0])));
		}
		else if (Idle > 0)
		{
			Out.Tip = Idle == 1 ? FirstIdle + " never fired a shot. Bring every unit near enough to fight."
				: std::to_string(Idle) + " of your units never fired a shot. Bring every unit near enough to fight.";
		}
		else if (Hit >= 2 && Hit * 3 >= Of)
		{
			Out.Tip = (Hit >= Of ? std::string(Of == 2 ? "Both units you led" : "All the units you led") : std::to_string(Hit) + " of the " + std::to_string(Of) + " units you led")
				+ " were hit from the side or from behind, where a hit does up to twice the harm. Keep them side by side, facing the enemy.";
		}
		return Out;
	}

	double HintShown(double Rested, size_t Letters)
	{
		// (a grown reader takes in some 17 letters a second: twice that long, but never under 4 s; the longest, what the bars
		// at the top say, has 258)
		const double Comes = 0.2, Fades = 0.6, Reads = std::clamp(1.5 + 0.12 * static_cast<double>(Letters), 4.0, 24.0);
		if (!(Rested >= Comes))
		{
			return 0.0;
		}
		return std::clamp((Comes + Reads + Fades - Rested) / Fades, 0.0, 1.0);
	}

	std::string HintOf(const std::string& Action)
	{
		struct Hint
		{
			const char* Action;
			const char* Says;
		};
		static constexpr Hint Hints[] = {
			{ "speed:0", "Stop the clock. You can look around and give orders while it stands." },
			{ "speed:on", "The clock runs on at the pace it had. Space does the same." },
			{ "speed:1", "The battle at its own pace." },
			{ "speed:2", "Twice as fast." },
			{ "speed:4", "Four times as fast." },
			{ "pace:slower", "One step slower. The minus key does the same." },
			{ "pace:faster", "One step faster. The plus key does the same." },
			{ "general:allback", "Break off the whole battle. You are asked once more before it is done." },
			{ "general:begin", "Start the clock. Your staff fights every unit you give no order." },
			{ "general:endbattle", "End the battle now. What is left of the beaten army gets away." },
			{ "general:endbattle:chase", "Call your men back. What is left of the beaten army gets away." },
			// (his own army beaten: the enemy's chase is fought out all the same, 28,471 men lost either way over Maine)
			{ "general:endbattle:lost", "Skip to the result. The chase is fought out without you, and costs you no more than staying." },
			{ "general:skipchase", "Skip to the result. The chase is fought out at once, and ends as it would if you watched it." },
			{ "general:endbattle:back", "Skip to the result. The way out is fought without you, and ends as it would if you stayed." },
			{ "general:map", "Back to your own view of the whole battle." },
			{ "general:film", "Watch the battle as a film. C or Esc brings you back." },
			{ "general:topview", "Look straight down on the field. Press again to go back." },
			{ "general:hillview", "Look along the ground from low down. Press again to go back." },
			{ "general:moment", "Go to where something is happening. When all is quiet, a map shows the time passing until something does." },
			{ "general:opening", "Give the order your chief of staff points out. Or let it pass: he takes it back by himself." },
			{ "general:opening:show", "Go to the unit he means and take it in hand, before you give the order." },
			{ "general:lockon", "Follow the unit in hand as it moves. Press again to let go." },
			{ "general:lockon:keepup", "Follow the unit in hand as it moves. With none in hand, the view keeps up with the fighting by itself. Press again to let go." },
			{ "general:ride", "Watch the unit in hand from close by, as a film. C or Esc brings you back." },
			{ "general:double", "Then click the ground: they go there at a run, faster but easier to hit, and short of breath on arrival." },
			{ "general:hold", "Stand where they are and fight whatever comes." },
			{ "general:fire", "Then click an enemy: your guns fire on it from where they stand. Click a wood or a house and anyone fires into it." },
			{ "general:smoke", "Then click where the smoke goes, or drag a line for it: it hides whoever stands behind it." },
			{ "general:gap", "Then click a hedge: a tank with hedge cutters opens a way through it." },
			{ "general:fallback", "Send them out of this battle: once back at your own edge of the field they are safe, but don't return. For a step back, click the ground behind them." },
			{ "general:wait", "Dig in and hold until the help on its way arrives." },
			{ "general:staff", "Hand them back: your staff gives them their orders again." },
			{ "general:patrol", "Send men out tonight to find where the enemy stands." },
			{ "map:fold", "Show or hide the small map of the field." } };
		for (const Hint& One : Hints)
		{
			if (Action == One.Action) return One.Says;
		}
		if (Action.rfind("general:view:", 0) == 0) return "Fly to a view you kept. Shift and click keeps the view you have now. The F keys do the same.";
		if (Action.rfind("general:group:", 0) == 0) return "The units you tied to this number. The number key takes them in hand.";
		return std::string();
	}
}
