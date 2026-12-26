// Ships are struck as the bombs land (AirShow::Show::SetShipStruck; AIR-SCENE.md item 148, the Battle rules card's row
// "flyShipStruck"; 24 December 2026: over every fleet played, a ship blew up 13 to 90 real seconds before a dive bomber had
// let a bomb go, and the bombs then came down round others).
//
// It plays each recorded battle over ships as the scene does (AAirBattle::Tick: the clock at x1 with the slower pace, the
// show), with the row off and on, and holds the row to what it says: every hit and every end the battle has, no more and
// no fewer, each hit of a dive strike in the very frame its bomb comes down on that ship's deck, the bombs that miss in
// the sea clear of every hull, and the clock at his pace till the last. The level bombers' the same (26 December 2026: a ship
// blew up 12 to 19 air seconds before the first bomb of a box was down, 3 to 5 km from the nearest). Torpedoes strike one
// ship after another, the one that ends first. Then the same with more hits than there are
// bombers to carry them, and with no bomber left at all: they are shown all the same, one after another, and soon. With
// the row off, the show to the byte as one never told of it. And, with --source, the scene's side.
//
// Usage: air_ship_struck_test <recording.json> ...
//        air_ship_struck_test --source <Source/TheaterCommand>
// Exit 1 on a failure.

#include "Battle/AirDesk.h"
#include "Battle/AirFeed.h"
#include "Battle/AirGround.h"
#include "Battle/AirShow.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
	using Vec = AirShow::Vec;
	int Failed = 0;

	void Check(bool bOk, const std::string& What, const std::string& Detail)
	{
		std::printf("  %s: %s%s%s%s\n", bOk ? "pass" : "FAIL", What.c_str(), Detail.empty() ? "" : " (", Detail.c_str(), Detail.empty() ? "" : ")");
		Failed += bOk ? 0 : 1;
	}

	bool ReadText(const std::string& Path, std::string& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		if (!In) return false;
		std::stringstream Text;
		Text << In.rdbuf();
		Out = Text.str();
		return true;
	}

	std::string Said(const char* How, double A, double B = 0.0, double C = 0.0)
	{
		char Line[240];
		std::snprintf(Line, sizeof Line, How, A, B, C);
		return Line;
	}

	enum class RowAs { Untold, Off, On };

	/** What one playing of a battle showed. */
	struct Played
	{
		std::map<int, std::vector<std::string>> Blows; // by ship, in order: "hit dive", "sunk explode"
		int Hits = 0;                 // dive hits and ends
		int Unborne = 0;              // of them, in a frame no bomb came down on that ship
		int Level = 0, LevelUnborne = 0; // the same for hits by level bombers
		double LevelFirst = -1.0;     // real time: the first of them
		std::map<int, double> Torpedoed, TorpedoEnds; // by ship: the air second its first torpedo struck; and it ended by one
		int Strikes = 0;              // bombs that came down on a deck
		double OffDeck = -1e9;        // the farthest of them past her sides or her ends, metres
		int Beside = 0;               // dive bombs that missed
		double Nearest = 1e9;         // the nearest of them to any hull, metres
		double FirstLetGo = -1.0;     // real time: the first dive bomber's bomb gone
		double FirstBomb = -1.0;      // and down
		double FirstHit = -1.0;       // and the first ship hit by one
		double LastHitAir = -1.0, CalledAir = -1.0;
		double Lowest = 1e9;          // the lowest a dive bomber flew, metres over the sea or the ground
		int Unsteady = 0;             // frames with a dive hit still to come and the clock not held to his pace
		std::uint64_t Sum = 1469598103934665603ull;
		AirShow::Checks Checked;
		// The words on the screen (AirDesk::Desk::Landed) against what has been drawn.
		double Early = 0.0;           // real seconds with a ship said hit or sunk that has not been drawn so
		double WorthEarly = 0.0;      // real seconds with the bombs counted for something before one ship is down, or one bomb
		double ToldFirst = -1.0;      // real time: the first news of who is ahead that the bombs turned
		double FirstSunk = -1.0, LastSunk = -1.0; // and the first and the last ship drawn sinking
		double RailTold = -1.0, HalfDown = -1.0, FirstDown = -1.0; // a railway cut told; half the bombs, and the first, down
		double CutSaid = -1.0;        // and the first frame the desk has the line cut
		int BombsAll = 0;
		int HitEnd = 0, SunkEnd = 0, HitTrue = 0, SunkTrue = 0;
		// (those lost to fire: the words count them ablaze and not sunk, AirDesk::Desk::ShipsAblaze)
		int AblazeEnd = 0, AblazeTrue = 0;
		bool bAblazeOver = false;
		bool bHeadTrue = false;       // at the end the desk has the battle's own count
		bool bWorthFell = false;      // what the bombs count for went down again
		int LeftEarly = 0;            // and in a frame after his countdown read "LEAVING THE TARGET AREA"
		int Unsaid = 0;               // bombs down and ships hit in a frame the desk had nothing more on its way (Desk::StillFalling)
	};

	void Mix(std::uint64_t& Sum, double V)
	{
		std::uint64_t Bits = 0;
		std::memcpy(&Bits, &V, sizeof Bits);
		Sum = (Sum ^ Bits) * 1099511628211ull;
	}

	/** How far P lies outside a ship's hull (0 or less: on her). */
	double OffHull(const AirShow::Ship& S, const Vec& P)
	{
		const double Dx = P.X - S.At.X, Dy = P.Y - S.At.Y, Sn = std::sin(S.Face), Cs = std::cos(S.Face);
		return std::max(std::fabs(Dx * Sn + Dy * Cs) - S.Long * 0.5, std::fabs(Dx * Cs - Dy * Sn) - S.Beam * 0.5);
	}

	Played Play(const AirFeed::Recording& Rec, RowAs Row)
	{
		Played Out;
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238u);
		AirFeed::Apply(Rec.Board, Show);
		Show.SetSmooth(true);
		Show.SetBombRun(true);
		if (Row != RowAs::Untold) Show.SetShipStruck(Row == RowAs::On);
		auto Land = Rec.Board.StageKey.empty() ? std::make_shared<const AirGround::BoardLand>(Rec.Board.Land) : nullptr;
		if (Land && !Land->IsEmpty()) Show.Ground = [Land](double X, double Y) { return Land->At(X, Y); };
		AirDesk::Desk Desk;
		Desk.SetLanded(Row == RowAs::On);
		Desk.SetRaidClock(true);
		std::string LineWas; // (the countdown as the frame before had it)
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
		std::set<int> HitDrawn, SunkDrawn, HitWas, SunkWas;
		for (const AirFeed::ShipRow& S : Rec.Views.front().ShipRows)
		{
			if (S.Hits > 0 || S.bSunk) HitWas.insert(S.Id);
			if (S.bSunk) SunkWas.insert(S.Id);
		}
		std::vector<double> BombTimes;
		double WorthWas = 0.0;
		AirDesk::Clock Clock;
		Clock.Speed = 1;
		Clock.SetRealPace(true);
		AirDesk::TimeCut Cut;
		size_t Next = 0;
		std::vector<AirShow::Ship> Ships; // (a view names them only where something of them has changed)
		auto Take = [&]
		{
			const AirFeed::Frame& F = Rec.Views[Next++];
			if (!F.Ships.empty()) Ships = F.Ships;
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
			Desk.Take(F);
			for (const AirShow::Event& E : F.Events) if (E.What == "air:ship-hit" && E.Strike == "dive") Out.CalledAir = std::max(Out.CalledAir, E.T * std::max(0.1, Rec.Board.Scale));
		};
		const double End = Rec.Views.back().Head.T, Scale = std::max(0.1, Rec.Board.Scale), Dt = 0.05;
		double T = Rec.Views.front().Head.T, Real = 0.0;
		while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0) Take();
		Show.Advance(T);
		while (T < End - 1e-9)
		{
			Clock.bStrike = Show.StrikeOn();
			std::string Tag;
			const double Asked = Clock.Step(Dt, Desk.Head(), Scale, Tag);
			const double Run = Cut.Step(Asked, Clock.PlayerRun(), Clock.FastShare(), Clock.Home(), Dt, Scale);
			if (Run <= 0.0 && Desk.Head().bOver) break;
			Real += Dt;
			T = std::min(End, T + Run);
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 1.0) Take();
			Show.Advance(T);
			Desk.Reach(Show.Shown());
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				Mix(Out.Sum, P.At.X + P.At.Y * 3.0 + P.At.Z * 7.0 + P.Bank);
				const auto G = Show.Groups().find(P.Group);
				if (G != Show.Groups().end() && G->second.Strike == "dive" && P.StickAway > 0 && Out.FirstLetGo < 0.0) Out.FirstLetGo = Real;
				if (G != Show.Groups().end() && G->second.Strike == "dive" && !P.bFalling && !P.bOnGround) Out.Lowest = std::min(Out.Lowest, P.At.Z - (Show.Ground ? Show.Ground(P.At.X, P.At.Y) : 0.0));
			}
			std::map<int, int> Down;
			int Came = 0;
			for (const AirShow::Fx& E : Show.Effects) Came += E.Kind == AirShow::FxKind::BombHit || E.Kind == AirShow::FxKind::ShipHit ? 1 : 0;
			for (const AirShow::Fx& E : Show.Effects)
			{
				Mix(Out.Sum, static_cast<double>(E.Kind) + E.At.X + E.At.Y * 3.0 + E.At.Z * 7.0 + E.Key + E.Size);
				if (E.Kind != AirShow::FxKind::BombHit || E.Key <= 0) continue;
				if (Out.FirstBomb < 0.0) Out.FirstBomb = Real;
				double Near = 1e9, Hers = 1e9;
				for (const AirShow::Ship& S : Ships)
				{
					Near = std::min(Near, OffHull(S, E.At));
					if (S.Id == E.Key) Hers = OffHull(S, E.At);
				}
				if (E.What == "ship")
				{
					Down[E.Key]++;
					Out.Strikes++;
					Out.OffDeck = std::max(Out.OffDeck, Hers);
				}
				else
				{
					Out.Beside++;
					Out.Nearest = std::min(Out.Nearest, Near);
				}
			}
			for (const AirShow::Fx& E : Show.Effects)
			{
				if (E.Kind == AirShow::FxKind::BombHit) BombTimes.push_back(Real);
				if (E.Kind == AirShow::FxKind::Dispatch && E.What == "air:rail" && Out.RailTold < 0.0) Out.RailTold = Real;
				if (E.Kind != AirShow::FxKind::ShipHit && E.Kind != AirShow::FxKind::ShipSunk) continue;
				(E.Kind == AirShow::FxKind::ShipHit ? HitDrawn : SunkDrawn).insert(E.Key);
				HitDrawn.insert(E.Key);
				if (E.Kind == AirShow::FxKind::ShipSunk)
				{
					Out.LastSunk = Real;
					if (Out.FirstSunk < 0.0) Out.FirstSunk = Real;
				}
				const bool bHit = E.Kind == AirShow::FxKind::ShipHit;
				Out.Blows[E.Key].push_back((bHit ? "hit " : "sunk ") + E.What);
				if (bHit && E.What == "torpedo" && !Out.Torpedoed.count(E.Key)) Out.Torpedoed[E.Key] = Show.AirNow();
				if (!bHit && Out.Torpedoed.count(E.Key)) Out.TorpedoEnds[E.Key] = Show.AirNow();
				if (bHit && E.What != "dive" && E.What != "torpedo")
				{
					Out.Level++;
					if (Out.LevelFirst < 0.0) Out.LevelFirst = Real;
					if (Down[E.Key]-- <= 0) Out.LevelUnborne++;
				}
				if (!bHit || E.What != "dive") continue;
				if (Out.FirstHit < 0.0) Out.FirstHit = Real;
				Out.LastHitAir = Show.AirNow();
				Out.Hits++;
				if (Down[E.Key]-- <= 0) Out.Unborne++;
			}
			Show.Effects.clear();
			// (as the scene has it: after the frame's effects are played, before the words are written. A bomb that comes down,
			// or a ship struck, while the words had it that nothing more was on its way)
			if (!Desk.StillFalling() && !Desk.Head().bOver) Out.Unsaid += Came;
			if (LineWas.rfind("LEAVING", 0) == 0 || LineWas.rfind("CLEAR", 0) == 0) Out.LeftEarly += Came;
			Desk.Landed(Show.Landed());
			const AirFeed::Top& Head = Desk.Head();
			if (!Head.bOver)
			{
				std::set<int> HitSo = HitWas, SunkSo = SunkWas;
				HitSo.insert(HitDrawn.begin(), HitDrawn.end());
				SunkSo.insert(SunkDrawn.begin(), SunkDrawn.end());
				if (Desk.ShipsHit() > static_cast<int>(HitSo.size()) || Desk.ShipsSunk() > static_cast<int>(SunkSo.size())) Out.Early += Dt;
				Out.bAblazeOver = Out.bAblazeOver || Desk.ShipsAblaze() < 0 || Desk.ShipsAblaze() > Desk.ShipsSunk();
				if (Head.Worth > 0.5 && (Rec.Views.front().ShipRows.empty() ? BombTimes.empty() : SunkDrawn.empty())) Out.WorthEarly += Dt;
			}
			if (Head.bCut && Out.CutSaid < 0.0) Out.CutSaid = Real;
			Out.bWorthFell = Out.bWorthFell || Head.Worth < WorthWas - 1e-9;
			WorthWas = Head.Worth;
			AirDesk::Words Words;
			Desk.Write(Dt, Show.Groups(), Tag, Words);
			LineWas = Words.RunLine;
			for (const AirHudWords::Told& L : Words.Heard) if (Out.ToldFirst < 0.0 && L.What == "swing" && L.Text.find("The bombs have struck home") == 0) Out.ToldFirst = Real;
		}
		Out.BombsAll = static_cast<int>(BombTimes.size());
		if (!BombTimes.empty())
		{
			Out.FirstDown = BombTimes.front();
			Out.HalfDown = BombTimes[(BombTimes.size() - 1) / 2];
		}
		Out.HitEnd = Desk.ShipsHit();
		Out.SunkEnd = Desk.ShipsSunk();
		Out.AblazeEnd = Desk.ShipsAblaze();
		for (size_t K = Rec.Views.size(); K-- > 0;)
		{
			if (Rec.Views[K].ShipRows.empty()) continue;
			for (const AirFeed::ShipRow& S : Rec.Views[K].ShipRows)
			{
				Out.HitTrue += S.Hits > 0 || S.bSunk ? 1 : 0;
				Out.SunkTrue += S.bSunk ? 1 : 0;
				Out.AblazeTrue += S.bSunk && S.SunkHow == "burn" ? 1 : 0;
			}
			break;
		}
		const AirFeed::Top& Last = Rec.Views.back().Head;
		Out.bHeadTrue = !Desk.StillFalling() && Desk.Head().Worth == Last.Worth && Desk.Head().Ratio == Last.Ratio && Desk.Head().Chance == Last.Chance;
		Out.Checked = Show.Checked();
		return Out;
	}

	/** The words on the screen: never a ship said hit or sunk before she is drawn so, nor anything the bombs are to count
	 * for; at the end, all the battle has. Was: with the row off, for what it was. */
	void WordsWait(const Played& Now, const Played& Was)
	{
		Check(Now.Early == 0.0 && Now.WorthEarly == 0.0, "the words never tell of a hit before it is seen", Said("%.2f and %.2f real s", Now.Early, Now.WorthEarly) + Said("; off, %.0f real s of ships said hit or sunk too soon, %.0f of what the bombs count for", Was.Early, Was.WorthEarly));
		Check(!Now.bWorthFell, "what the bombs count for only goes up", "");
		Check(Now.Unsaid == 0, "no bomb comes down and no ship is hit once the words have it that all have", Said("%.0f", Now.Unsaid));
		Check(Now.LeftEarly == 0, "nor once he reads that his bombers are leaving the target", Said("%.0f; off, %.0f", Now.LeftEarly, Was.LeftEarly));
		Check(Now.bHeadTrue && Now.HitEnd == Now.HitTrue && Now.SunkEnd == Now.SunkTrue, "and at the end they have it all", Said("%.0f ships hit, %.0f sunk", Now.HitEnd, Now.SunkEnd));
		// (the film critic's A7, 25 December 2026: "sunk: 1" over a carrier that floats upright under her fires)
		Check(!Now.bAblazeOver && Now.AblazeEnd == Now.AblazeTrue, "a ship lost to fire is counted ablaze, never more of them than are lost", Said("%.0f of the %.0f lost burn out afloat", Now.AblazeEnd, Now.SunkEnd));
		// (a fleet: with the first ship seen to go down or a later one; a town: with the bombs)
		const bool bShips = Now.LastSunk >= 0.0;
		const double From = bShips ? Now.FirstSunk : Now.HalfDown, Till = bShips ? Now.LastSunk : Now.FirstDown + 60.0;
		if (Was.ToldFirst >= 0.0) Check(Now.ToldFirst >= From - 1e-9 && Now.ToldFirst <= Till + 0.2, "\"the bombs have struck home\" once they have",
			Said(bShips ? "told at %.0f s, the first ship seen to go at %.0f s, the last at %.0f s" : "told at %.0f s, the bombs down at %.0f to %.0f s", Now.ToldFirst, From, Till) + Said(bShips ? "; off, told at %.0f s, the first seen to go at %.0f s" : "; off, told at %.0f s, half down at %.0f s", Was.ToldFirst, bShips ? Was.FirstSunk : Was.HalfDown));
	}

	int Blows(const std::map<int, std::vector<std::string>>& All)
	{
		int Count = 0;
		for (const auto& One : All) Count += static_cast<int>(One.second.size());
		return Count;
	}

	/** The level bombers' hits, and the torpedoes'. */
	void LevelsWait(const Played& Now, const Played& Was, int Told, bool bTorpedoes)
	{
		if (Told > 0)
		{
			Check(Now.Level == Told, "every hit by a level bomber shown", std::to_string(Now.Level));
			Check(Now.LevelUnborne == 0, "each in the frame its bomb comes down on that ship", std::to_string(Now.LevelUnborne) + " with no bomb; off, " + std::to_string(Was.LevelUnborne) + " of " + std::to_string(Was.Level));
			Check(Now.LevelFirst >= Now.FirstDown, "no ship hit before a bomb is down", Said("%.0f s, the first bomb down at %.0f s", Now.LevelFirst, Now.FirstDown) + Said("; off, %.0f s, the first down at %.0f s", Was.LevelFirst, Was.FirstDown));
			Check(Now.Checked.LevelBombs > 0 && Now.Nearest >= 7.0, "one that misses, in the sea clear of every hull", Said("%.0f laid, the nearest %.0f m off", Now.Checked.LevelBombs, Now.Nearest));
			Check(Now.Checked.LevelMove <= 1550.0, "none moved farther than the drift of its fall", Said("%.0f m at the most", Now.Checked.LevelMove));
		}
		if (bTorpedoes && Now.Torpedoed.size() > 1)
		{
			std::vector<double> At;
			for (const auto& One : Now.Torpedoed) At.push_back(One.second);
			std::sort(At.begin(), At.end());
			double Least = 1e9;
			for (size_t K = 1; K < At.size(); ++K) Least = std::min(Least, At[K] - At[K - 1]);
			const bool bFirst = Now.TorpedoEnds.empty() || std::any_of(Now.TorpedoEnds.begin(), Now.TorpedoEnds.end(), [&](const auto& One) { return Now.Torpedoed.at(One.first) <= At.front() + 1e-6; });
			Check((At.size() > 6 || Least > 0.5) && bFirst, "torpedoed ships struck one after another, one that ends first", Said("%.0f of them over %.1f air s, %.1f s apart at the least", static_cast<double>(At.size()), At.back() - At.front(), Least));
		}
	}

	/** Each ship's blows as counted, whatever the order the strikes' came in. */
	std::map<int, std::vector<std::string>> Sorted(std::map<int, std::vector<std::string>> All)
	{
		for (auto& One : All) std::sort(One.second.begin(), One.second.end());
		return All;
	}

	int Count(const std::string& In, const std::string& What)
	{
		int N = 0;
		for (size_t At = In.find(What); At != std::string::npos; At = In.find(What, At + What.size())) ++N;
		return N;
	}

	void Source(const std::string& Root)
	{
		std::printf("the scene's side\n");
		std::string Battle, Rules, Ship;
		if (!ReadText(Root + "/Battle/AirBattle.cpp", Battle) || !ReadText(Root + "/Battle/LandLive.cpp", Rules) || !ReadText(Root + "/Release2Ship.cpp", Ship))
		{
			Check(false, "the source is there", Root);
			return;
		}
		Check(Count(Rules, "{ TEXT(\"flyShipStruck\"), TEXT(\"Ships are struck as the bombs land\")") == 1 && Count(Rules, "TEXT(\"TheaterAirNoShipStruck\"), false, TEXT(\"TheaterAirShipStruck\")") == 1
			&& Count(Ship, "{ TEXT(\"flyShipStruck\"), EKind::LandRule") == 1, "the row on the Battle rules card, and shipped by the list", "");
		Check(Count(Battle, "return FLandLive::RuleNow(TEXT(\"flyShipStruck\"));") == 1 && Count(Battle, "	ShipStruckRead(S.Show);") == 2 && Count(Battle, "Show.SetShipStruck(ShipStruckOn());") == 1,
			"read once as a battle opens, a replay's and a live one's", std::to_string(Count(Battle, "	ShipStruckRead(S.Show);")));
		Check(Count(Battle, "	S.Desk.SetLanded(S.Show.ShipStruck());") == 2 && Count(Battle, "	S.Desk.Landed(S.Show.Landed());") == 1 && Battle.find("	S.Desk.Reach(S.Show.Shown());") < Battle.find("	S.Desk.Landed(S.Show.Landed());")
			&& Battle.find("	S.Desk.Landed(S.Show.Landed());") < Battle.find("	S.Desk.Write(Real"), "the words told each frame what has landed, before they are written", "");
		Check(Count(Battle, "if (FBattleEffects* Kit = E.What != \"ship\" ? GroundKit() : nullptr)") == 1, "no column of water where a bomb strikes a deck: the stage draws it", "");
	}
}

int main(int Argc, char** Argv)
{
	if (Argc == 3 && std::string(Argv[1]) == "--source")
	{
		Source(Argv[2]);
		return Failed ? 1 : 0;
	}
	int Fleets = 0, Carried = 0;
	for (int A = 1; A < Argc; ++A)
	{
		std::string Text, Error;
		AirFeed::Recording Rec;
		if (!ReadText(Argv[A], Text) || !AirFeed::ReadRecording(Text, Rec, Error))
		{
			std::printf("%s: %s\n", Argv[A], Error.c_str());
			return 1;
		}
		int Told = 0, Levels = 0;
		std::set<int> Torpedoers;
		for (const AirFeed::Frame& F : Rec.Views)
		{
			for (const AirShow::Event& E : F.Events)
			{
				if (E.What != "air:ship-hit") continue;
				Told += E.Strike == "dive" ? 1 : 0;
				Levels += E.Strike != "dive" && E.Strike != "torpedo" ? 1 : 0;
				if (E.Strike == "torpedo") Torpedoers.insert(E.Unit);
			}
		}
		const Played Never = Play(Rec, RowAs::Untold), Was = Play(Rec, RowAs::Off), Now = Play(Rec, RowAs::On);
		std::printf("%s: %d hits by dive bombers, %d by level bombers\n", Rec.Key.c_str(), Told, Levels);
		Check(Never.Sum == Was.Sum, "off, the show to the byte as one never told of the row", "");
		LevelsWait(Now, Was, Levels, Torpedoers.size() == 1);
		if (Told == 0)
		{
			if (Rec.Views.front().ShipRows.empty()) Check(Now.Sum == Was.Sum, "no ship here: on, the same show too", "");
			else Check(Sorted(Now.Blows) == Sorted(Was.Blows), "every hit and every end the battle has, no more and no fewer", std::to_string(Blows(Now.Blows)) + " shown");
			WordsWait(Now, Was);
			// The same raid with the railway cut by it, told as the battle tells it: in the moment the bombs are let go.
			AirFeed::Recording Cut = Rec;
			bool bCut = false;
			for (AirFeed::Frame& F : Cut.Views)
			{
				const auto Bombs = std::find_if(F.Events.begin(), F.Events.end(), [](const AirShow::Event& E) { return E.What == "air:bombs"; });
				if (!bCut && Bombs != F.Events.end())
				{
					AirShow::Event Rail = *Bombs;
					Rail.What = "air:rail";
					Rail.Text = "The railway through the town is cut.";
					Rail.Unit = -1;
					Rail.bAt = false;
					F.Events.insert(Bombs, Rail);
					bCut = true;
				}
				F.Head.bCut = bCut;
			}
			if (bCut)
			{
				const Played Cuts = Play(Cut, RowAs::On), CutWas = Play(Cut, RowAs::Off);
				Check(Cuts.RailTold >= Cuts.HalfDown - 0.5 && Cuts.RailTold < Cuts.HalfDown + 6.0 && Cuts.CutSaid >= Cuts.HalfDown - 0.5 && Cuts.CutSaid < Cuts.HalfDown + 6.0, "a railway is cut when half the bombs are down",
					Said("half down at %.0f s, told at %.0f s, on the screen at %.0f s", Cuts.HalfDown, Cuts.RailTold, Cuts.CutSaid) + Said("; off, half down at %.0f s, told at %.0f s, on the screen at %.0f s", CutWas.HalfDown, CutWas.RailTold, CutWas.CutSaid));
			}
			continue;
		}
		++Fleets;
		Carried += Now.Hits;
		Check(Sorted(Now.Blows) == Sorted(Was.Blows) && Now.Hits == Told, "every hit and every end the battle has, no more and no fewer", std::to_string(Blows(Now.Blows)) + " shown, " + std::to_string(Blows(Was.Blows)) + " with it off");
		Check(Now.Unborne == 0 && Now.Checked.BlowsLoose == 0, "each hit in the frame its bomb comes down on that ship", std::to_string(Now.Unborne) + " with no bomb; off, " + std::to_string(Was.Unborne) + " of " + std::to_string(Was.Hits));
		Check(Now.FirstLetGo >= 0.0 && Now.FirstHit > Now.FirstLetGo, "no ship hit before a bomb is let go",
			Said("the first bomb gone at %.0f s, the first ship hit at %.0f s", Now.FirstLetGo, Now.FirstHit) + Said("; off, gone at %.0f s, hit at %.0f s", Was.FirstLetGo, Was.FirstHit));
		Check(Now.FirstBomb < Now.FirstHit, "the first bomb down misses", Said("%.0f s, then a hit at %.0f s", Now.FirstBomb, Now.FirstHit));
		Check(Now.Strikes >= Now.Hits && Now.OffDeck <= 0.0 && Now.OffDeck > -100.0, "a bomb that hits comes down on her deck", Said("%.0f, the farthest %.1f m inside her side", Now.Strikes, -Now.OffDeck));
		Check(Now.Beside > 0 && Now.Nearest >= 7.0 && Now.Nearest < 200.0, "one that misses, in the sea clear of every hull", Said("%.0f, the nearest %.0f m off", Now.Beside, Now.Nearest));
		Check(Now.Checked.ShipBombMove <= 45.0, "a dive bomber's aim is her bomb's: none drawn sideways as it falls", Said("%.0f m at most", Now.Checked.ShipBombMove));
		WordsWait(Now, Was);
		Check(Now.LastHitAir - Now.CalledAir < 130.0, "all of them within the strike", Said("%.0f air s after the battle has them hit", Now.LastHitAir - Now.CalledAir));
		Check(Now.Lowest > 10.0, "her dive ends in the air", Said("%.0f m over the sea at the lowest", Now.Lowest));
		// The same strike by the types that carry torpedoes on other days: the British carriers dived with Swordfish and with
		// Barracudas. (They pulled out like level bombers, 1,400 m under the sea: the air battle tester, 26 December 2026.)
		for (const char* Type : { "Swordfish", "Barracuda" })
		{
			AirFeed::Recording Other = Rec;
			for (AirFeed::Frame& F : Other.Views) for (AirShow::Group& G : F.Groups) if (G.Strike == "dive") G.Model = Type;
			const Played Dived = Play(Other, RowAs::On);
			Check(Dived.Lowest > 10.0 && Dived.Hits == Told && Dived.Unborne == 0, std::string(Type) + " crews sent to dive pull out over the sea too, and hit as many",
				Said("%.0f m at the lowest, %.0f hits, %.0f of them with no bomb", Dived.Lowest, Dived.Hits, Dived.Unborne));
		}
		// More hits than there are bombers to carry them: six times each. And none at all to carry them: no bombs called.
		AirFeed::Recording Many = Rec, None = Rec;
		int Sixfold = 0;
		for (AirFeed::Frame& F : Many.Views)
		{
			std::vector<AirShow::Event> Events;
			for (const AirShow::Event& E : F.Events)
			{
				const int Times = E.What == "air:ship-hit" && E.Strike == "dive" ? 6 : 1;
				Sixfold += Times == 6 ? 6 : 0;
				for (int K = 0; K < Times; ++K) Events.push_back(E);
			}
			F.Events = Events;
		}
		std::vector<int> Divers;
		for (const AirFeed::Frame& F : None.Views) for (const AirShow::Group& G : F.Groups) if (G.Strike == "dive") Divers.push_back(G.Id);
		for (AirFeed::Frame& F : None.Views)
			F.Events.erase(std::remove_if(F.Events.begin(), F.Events.end(), [&Divers](const AirShow::Event& E) { return E.What == "air:bombs" && std::count(Divers.begin(), Divers.end(), E.Unit) > 0; }), F.Events.end());
		const Played Six = Play(Many, RowAs::On), Bare = Play(None, RowAs::On);
		Check(Six.Early == 0.0 && Bare.Early == 0.0 && Six.bHeadTrue && Bare.bHeadTrue, "nor there do the words tell of a hit before it is seen", "");
		Check(Six.Hits == Sixfold && Six.LastHitAir - Six.CalledAir < 150.0, "more hits than bombers: every one shown, one after another",
			std::to_string(Six.Hits) + " of " + std::to_string(Sixfold) + Said(", the last %.0f air s after, %.0f of them with no bomb", Six.LastHitAir - Six.CalledAir, Six.Checked.BlowsLoose));
		Check(Bare.Hits == Told && Sorted(Bare.Blows) == Sorted(Was.Blows), "no bomber to carry them: every one shown all the same", std::to_string(Bare.Hits) + Said(", the last %.0f air s after", Bare.LastHitAir - Bare.CalledAir));
	}
	Check(Fleets >= 4 && Carried >= 10, "at least four battles over ships", std::to_string(Fleets) + ", " + std::to_string(Carried) + " hits carried by their bombs");
	std::printf(Failed ? "%d CHECKS FAILED\n" : "ALL CHECKS PASSED\n", Failed);
	return Failed ? 1 : 0;
}
