// The rules' aces in the picture (release 2, the Battle rules card's row flyAces; Brian, 11 December 2026, item 22: "see
// them perform and watch how they do and if they survive the battle"). The scene paints a group's ace on its first
// aircraft (AAirBattle AceLead). AirShow PickToFall keeps that aircraft flying while the rules say its ace lives, and
// brings it down for the loss the rules say was his (air:lost extra.aceDown), so the painted aircraft goes down when, and
// only when, the dispatches say he did. No recording carries an ace yet (the rules send one only with the row on, from
// a campaign group with a record), so this probe gives one to every fighter group of each recording it is handed, in
// the views as read, and plays it three ways at 30 frames a second:
//   - as recorded, no ace (the scene as before);
//   - an ace in every fighter group, no loss his: no group's first aircraft may fall while another of the group flies,
//     and every group must lose as many models as with no ace (the rules' count is untouched);
//   - the same, and one loss of each group that loses a model (its middle one) his: his first aircraft must start down
//     within 30 battle seconds of it, and again the models lost are the same.
// Usage: air_ace_fall_probe <recording.json> ...   (exit 1 on a failure)
#include "Battle/AirFeed.h"
#include "Battle/AirShow.h"
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	struct Played
	{
		std::map<int, int> First;          // group: its first aircraft's key (the lowest seen)
		std::map<int, double> FirstDown;   // group: when its first aircraft started down
		std::map<int, int> Down;           // group: models seen starting down
		std::map<int, int> LeftUp;         // group: models still up when its first started down
		std::map<int, double> LastSeen;    // group: the last battle second its first aircraft was in the picture
	};

	Played Play(const AirFeed::Recording& Rec)
	{
		AirShow::Show Show(Rec.Seed ? Rec.Seed : 238);
		AirFeed::Apply(Rec.Board, Show);
		size_t Taken = 0;
		auto TakeNext = [&]()
		{
			const AirFeed::Frame& F = Rec.Views[Taken++];
			Show.Take(F.Head.T, F.Groups, F.Events, F.Ships, &F.Marks);
		};
		TakeNext();
		if (Taken < Rec.Views.size()) TakeNext();
		double T = Rec.Views.front().Head.T;
		const double EndT = Rec.Views.back().Head.T;
		Played Out;
		std::set<int> Seen;
		while (T < EndT - 1e-9)
		{
			T = std::min(EndT, T + 1.0 / 30.0);
			while (Taken < Rec.Views.size() && Rec.Views[Taken - 1].Head.T <= T + 1e-9) TakeNext();
			Show.Advance(T);
			std::map<int, int> Up;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				auto It = Out.First.find(P.Group);
				if (It == Out.First.end()) Out.First[P.Group] = P.Key;
				else It->second = std::min(It->second, P.Key);
				if (!P.bFalling) ++Up[P.Group];
			}
			for (const AirShow::PlaneOut& P : Show.Planes())
				if (P.Key == Out.First[P.Group]) Out.LastSeen[P.Group] = T;
			for (const AirShow::PlaneOut& P : Show.Planes())
			{
				if (!P.bFalling || !Seen.insert(P.Key).second) continue;
				++Out.Down[P.Group];
				if (P.Key == Out.First[P.Group])
				{
					Out.FirstDown[P.Group] = T;
					Out.LeftUp[P.Group] = Up[P.Group];
				}
			}
		}
		return Out;
	}
}

int main(int Argc, char** Argv)
{
	int Fails = 0;
	for (int A = 1; A < Argc; ++A)
	{
		std::ifstream In(Argv[A], std::ios::binary);
		std::stringstream Buf;
		Buf << In.rdbuf();
		AirFeed::Recording Rec;
		std::string Err;
		if (!AirFeed::ReadRecording(Buf.str(), Rec, Err))
		{
			std::fprintf(stderr, "%s: %s\n", Argv[A], Err.c_str());
			return 2;
		}
		const int Before = Fails;
		const Played Plain = Play(Rec);
		// An ace in every fighter group, in every view.
		AirFeed::Recording Aces = Rec;
		std::set<int> Fighters;
		for (AirFeed::Frame& F : Aces.Views)
			for (AirShow::Group& G : F.Groups)
				if (G.bFighter)
				{
					G.AceName = "Probe Ace " + std::to_string(G.Id);
					G.AceKills = 12;
					Fighters.insert(G.Id);
				}
		const Played Kept = Play(Aces);
		// And one loss of each fighter group that loses a model, its middle one, his.
		AirFeed::Recording Falls = Aces;
		std::map<int, std::vector<std::pair<size_t, size_t>>> Losses;
		for (size_t V = 0; V < Falls.Views.size(); ++V)
			for (size_t K = 0; K < Falls.Views[V].Events.size(); ++K)
			{
				const AirShow::Event& E = Falls.Views[V].Events[K];
				if (E.What == "air:lost" && E.Models > 0 && Fighters.count(E.Unit)) Losses[E.Unit].push_back({ V, K });
			}
		std::map<int, double> HisAt;
		for (const auto& [Id, List] : Losses)
		{
			AirShow::Event& E = Falls.Views[List[List.size() / 2].first].Events[List[List.size() / 2].second];
			E.AceDown = "Probe Ace " + std::to_string(Id);
			HisAt[Id] = E.T;
		}
		const Played Fell = Play(Falls);
		int Groups = 0, FirstsDownPlain = 0, Home = 0;
		for (int Id : Fighters)
		{
			++Groups;
			const auto Count = [Id](const Played& P) { const auto It = P.Down.find(Id); return It == P.Down.end() ? 0 : It->second; };
			if (Plain.FirstDown.count(Id)) ++FirstsDownPlain;
			if (Count(Kept) != Count(Plain) || Count(Fell) != Count(Plain))
			{
				std::printf("FAIL: %s group %d: models down %d with no ace, %d with one kept up, %d with his loss\n", Argv[A], Id, Count(Plain), Count(Kept), Count(Fell));
				++Fails;
			}
			if (Kept.FirstDown.count(Id) && Kept.LeftUp.at(Id) > 1)
			{
				std::printf("FAIL: %s group %d: its ace's aircraft went down at %.1f with %d of the group still up, though no loss was his\n", Argv[A], Id, Kept.FirstDown.at(Id), Kept.LeftUp.at(Id) - 1);
				++Fails;
			}
			// (a first aircraft the show had already flown home and out of the picture is gone: his loss falls on another, as
			// before; on its way home it is still caught)
			const bool bHome = HisAt.count(Id) && !Fell.FirstDown.count(Id) && Fell.LastSeen.count(Id) && Fell.LastSeen.at(Id) < HisAt.at(Id) + 30.0;
			if (bHome) ++Home;
			if (HisAt.count(Id) && !bHome && (!Fell.FirstDown.count(Id) || Fell.FirstDown.at(Id) > HisAt.at(Id) + 30.0 || Fell.FirstDown.at(Id) < HisAt.at(Id) - 1e-6))
			{
				std::printf("FAIL: %s group %d: his loss at %.1f, his aircraft %s\n", Argv[A], Id, HisAt.at(Id),
				            Fell.FirstDown.count(Id) ? ("down at " + std::to_string(Fell.FirstDown.at(Id))).c_str() : "never down");
				++Fails;
			}
		}
		std::printf("air_ace_fall_probe %s: %d fighter groups (%d of whose first aircraft fell with no ace), %zu given a loss of their ace (%d of them"
		            " already flown home and gone); %s\n", Argv[A], Groups, FirstsDownPlain, HisAt.size(), Home, Fails > Before ? "FAIL" : "pass");
	}
	return Fails ? 1 : 0;
}
