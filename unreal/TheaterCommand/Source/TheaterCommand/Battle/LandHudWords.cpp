#include "Battle/LandHudWords.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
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

		/** What several units of a kind are told to be doing: after "5 of your units" or "5 enemy units". Small: the news
		 * that gives way first. */
		struct Kind
		{
			const char* What;
			const char* Do;
			bool bSmall;
		};
		constexpr Kind Kinds[] = {
			{ "contact", "are in action", false },
			{ "flanked", "are hit from the side or from behind", false },
			{ "wavering", "are shaken", false },
			{ "routing", "break and run", false },
			{ "rallied", "have rallied", false },
			{ "gone", "have fled the field", false },
			{ "withdrawn", "have fallen back out of the battle", false },
			{ "land:found", "have left cover and can be seen", false },
			{ "land:hidden", "are out of the enemy's sight", true },
			{ "land:smoke", "lay smoke screens", true },
			{ "land:bearers", "carry back their wounded", true },
			{ "land:wire", "have telephone lines cut", true },
			{ "land:mend", "have their telephone lines mended", true },
			{ "land:cut", "cut gaps through the hedges", true },
			{ "land:lane", "flatten ways through the hedges", true } };

		const Kind* KindOf(const std::string& What)
		{
			for (const Kind& One : Kinds)
			{
				if (What == One.What) return &One;
			}
			return nullptr;
		}
	}

	std::string Aim::Line() const
	{
		return Task.empty() || Time.empty() ? Task : Task + "  \xC2\xB7  " + Time;
	}

	Aim AimAt(const LandFeed::Recording& Rec, double Battle, bool bFallingBack)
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
		return Out;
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
				Groups.push_back({ Is, E.What, E.Text, Side, E.T, E.T, {}, {} });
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
			const auto Small = std::find_if(Up.begin(), Up.end(), [](const Group& G) { return G.Is && G.Is->bSmall; });
			Up.erase(Small != Up.end() ? Small : Up.begin());
		}
		std::vector<LandDesk::Line> Out;
		for (const Group& G : Up)
		{
			LandDesk::Line L;
			L.T = G.Last;
			L.Side = G.Side;
			L.Age = std::clamp((Battle - G.Last) / Stays, 0.0, 1.0);
			// (the enemy's by number as well: they are told one by one today, so nothing new is given away)
			L.Text = G.Is && G.Units.size() > 1
				? std::to_string(G.Units.size()) + (G.Side == Rec.Me ? " of your units " : " enemy units ") + G.Is->Do + "."
				: G.Text;
			Out.push_back(L);
		}
		return Out;
	}

	bool TellsLossesOnly(const std::string& Line)
	{
		return Line.rfind("By the day's end, ", 0) == 0 || Line.rfind("In all, ", 0) == 0;
	}

	std::string Verdict(const std::string& Level, const Day& Of)
	{
		if (Level.empty()) return std::string();
		std::string Out = Level;
		if (Out.rfind("Close ", 0) == 0)
		{
			// (the campaign's middle band, below two to one: 3,300 men lost against 24,500 was "a narrow victory" too)
			const bool bWon = Out == "Close victory";
			const double Winners = Of.MenLost[bWon ? 0 : 1], Losers = Of.MenLost[bWon ? 1 : 0];
			const bool bClear = Of.bShow && Losers >= 2.0 * Winners && Losers > 0.0;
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
			Down[B.Side] += B.Afv * std::clamp(1.0 - It->second->Str, 0.0, 1.0);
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
			const double Cost = B->second->Men0 * std::clamp(1.0 - U->second->Str, 0.0, 1.0);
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
			Unit.Left = std::clamp(It->second->Str, 0.0, 1.0);
			Unit.bMarked = true;
			if (State == "routing" || State == "gone") Unit.Word = "FLED";
			else if (State == "withdrawn") Unit.Word = "FELL BACK";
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
				Unit.Word = Unit.Left < 0.25 ? "ALMOST GONE" : Unit.Left < 0.5 ? "HARD HIT" : bLost ? "FELL BACK" : "STEADY";
				Unit.bMarked = Unit.Left < 0.5;
			}
			if (Unit.Left < WorstLeft)
			{
				WorstLeft = Unit.Left;
				Worst = Out.Units.size();
			}
			Out.Units.push_back(Unit);
		}
		if (Out.Units.empty()) return Out;
		if (WorstLeft >= 0.5 && WorstLeft < 0.75 && (Out.Units[Worst].Word == "STEADY" || Out.Units[Worst].Word == "FELL BACK"))
		{
			Out.Units[Worst].Word = "HARDEST HIT";
			Out.Units[Worst].bMarked = true;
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
		std::set<int> Flanked;
		for (const LandFeed::Event& E : Rec.Events)
		{
			if (E.What == "flanked" && LandFeed::SideOf(E.Side) == Me && E.Unit >= 0 && (Rec.After <= 0 || E.T < Rec.AfterAt)) Flanked.insert(E.Unit);
		}
		const int Of = static_cast<int>(Out.Units.size()), Hit = static_cast<int>(Flanked.size());
		const bool bWon = LandFeed::SideOf(Rec.Result.Winner) == Me;
		if (Rec.Result.How == "withdrew" || (bWon && Rec.Result.Level.rfind("Close", 0) != 0)) return Out;
		if (Against >= 2 && Against * 3 >= Attacks)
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
			Out.Tip = (Hit >= Of ? std::string(Of == 2 ? "Both your units" : "All your units") : std::to_string(Hit) + " of your " + std::to_string(Of) + " units")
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
			{ "speed:1", "The battle at its own pace." },
			{ "speed:2", "Twice as fast." },
			{ "speed:4", "Four times as fast." },
			{ "pace:slower", "One step slower. The minus key does the same." },
			{ "pace:faster", "One step faster. The plus key does the same." },
			{ "general:allback", "Break off the whole battle. You are asked once more before it is done." },
			{ "general:begin", "Start the clock. Your staff fights every unit you give no order." },
			{ "general:endbattle", "End the battle now. What is left of the beaten army gets away." },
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
			{ "general:fallback", "Pull back out of the fight toward your own edge of the field." },
			{ "general:wait", "Dig in and hold until the help on its way arrives." },
			{ "general:staff", "Hand them back: your staff gives them their orders again." },
			{ "general:patrol", "Send men out tonight to find where the enemy stands." },
			{ "map:fold", "Show or hide the small map of the field." } };
		for (const Hint& One : Hints)
		{
			if (Action == One.Action) return One.Says;
		}
		if (Action.rfind("general:view:", 0) == 0) return "Fly to a view you kept. Shift and click keeps the view you have now.";
		if (Action.rfind("general:group:", 0) == 0) return "The units you tied to this number. The number key takes them in hand.";
		return std::string();
	}
}
