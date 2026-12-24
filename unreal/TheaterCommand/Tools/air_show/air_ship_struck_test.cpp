// Ships are struck as the bombs land (AirShow::Show::SetShipStruck; AIR-SCENE.md item 148, the Battle rules card's row
// "flyShipStruck"; 24 December 2026: over every fleet played, a ship blew up 13 to 90 real seconds before a dive bomber had
// let a bomb go, and the bombs then came down round others).
//
// It plays each recorded battle over ships as the scene does (AAirBattle::Tick: the clock at x1 with the slower pace, the
// show), with the row off and on, and holds the row to what it says: every hit and every end the battle has, no more and
// no fewer, each hit of a dive strike in the very frame its bomb comes down on that ship's deck, the bombs that miss in
// the sea clear of every hull, and the clock at his pace till the last. Then the same with more hits than there are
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
		int Strikes = 0;              // bombs that came down on a deck
		double OffDeck = -1e9;        // the farthest of them past her sides or her ends, metres
		int Beside = 0;               // dive bombs that missed
		double Nearest = 1e9;         // the nearest of them to any hull, metres
		double FirstLetGo = -1.0;     // real time: the first dive bomber's bomb gone
		double FirstBomb = -1.0;      // and down
		double FirstHit = -1.0;       // and the first ship hit by one
		double LastHitAir = -1.0, CalledAir = -1.0;
		int Unsteady = 0;             // frames with a dive hit still to come and the clock not held to his pace
		std::uint64_t Sum = 1469598103934665603ull;
		AirShow::Checks Checked;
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
		Desk.Begin(Rec.Board, Rec.Views.front().Head.Me);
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
			}
			std::map<int, int> Down;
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
				if (E.Kind != AirShow::FxKind::ShipHit && E.Kind != AirShow::FxKind::ShipSunk) continue;
				const bool bHit = E.Kind == AirShow::FxKind::ShipHit;
				Out.Blows[E.Key].push_back((bHit ? "hit " : "sunk ") + E.What);
				if (!bHit || E.What != "dive") continue;
				if (Out.FirstHit < 0.0) Out.FirstHit = Real;
				Out.LastHitAir = Show.AirNow();
				Out.Hits++;
				if (Down[E.Key]-- <= 0) Out.Unborne++;
			}
			Show.Effects.clear();
		}
		Out.Checked = Show.Checked();
		return Out;
	}

	int Blows(const std::map<int, std::vector<std::string>>& All)
	{
		int Count = 0;
		for (const auto& One : All) Count += static_cast<int>(One.second.size());
		return Count;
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
		int Told = 0;
		for (const AirFeed::Frame& F : Rec.Views) for (const AirShow::Event& E : F.Events) Told += E.What == "air:ship-hit" && E.Strike == "dive" ? 1 : 0;
		const Played Never = Play(Rec, RowAs::Untold), Was = Play(Rec, RowAs::Off), Now = Play(Rec, RowAs::On);
		std::printf("%s: %d hits by dive bombers\n", Rec.Key.c_str(), Told);
		Check(Never.Sum == Was.Sum, "off, the show to the byte as one never told of the row", "");
		if (Told == 0)
		{
			Check(Now.Sum == Was.Sum, "no dive bomber hits a ship here: on, the same show too", "");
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
		Check(Now.LastHitAir - Now.CalledAir < 130.0, "all of them within the strike", Said("%.0f air s after the battle has them hit", Now.LastHitAir - Now.CalledAir));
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
		Check(Six.Hits == Sixfold && Six.LastHitAir - Six.CalledAir < 150.0, "more hits than bombers: every one shown, one after another",
			std::to_string(Six.Hits) + " of " + std::to_string(Sixfold) + Said(", the last %.0f air s after, %.0f of them with no bomb", Six.LastHitAir - Six.CalledAir, Six.Checked.BlowsLoose));
		Check(Bare.Hits == Told && Sorted(Bare.Blows) == Sorted(Was.Blows), "no bomber to carry them: every one shown all the same", std::to_string(Bare.Hits) + Said(", the last %.0f air s after", Bare.LastHitAir - Bare.CalledAir));
	}
	Check(Fleets >= 4 && Carried >= 10, "at least four battles over ships", std::to_string(Fleets) + ", " + std::to_string(Carried) + " hits carried by their bombs");
	std::printf(Failed ? "%d CHECKS FAILED\n" : "ALL CHECKS PASSED\n", Failed);
	return Failed ? 1 : 0;
}
