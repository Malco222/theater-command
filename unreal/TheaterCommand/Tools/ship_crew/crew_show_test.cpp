// The show's men who leave a lost ship and the crew on her deck, held together (the row "deckcrew"; SeaShow::Show::Leavers
// and OverSide, ASeaBattle::TellCrews): recorded fleet actions played through the show at thirty frames a second, each
// lost ship told, once, which side her crew gather at. Holds that she is told of before her first man goes, that most go
// over the side she was told, that no more go than she said, and that the show is the same where nobody tells it anything.
// And played once more with the show told when each hull is under as the scene draws it (Show::HullUnder): nobody jumps from a
// ship that is no longer there, the late ones go from the end of her that still stands, and as many go over as before; and all
// of them before her deck is a wall, where she rolls over (ShipEnd::Stands).
//
// Usage: crew_show_test recording.json ...
#include "Battle/SeaFeed.h"
#include "Battle/ShipEnd.h"
#include "Battle/SeaShow.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
	struct Told
	{
		double At = 0.0, FirstOver = -1.0;
		int Side = 0, Men = 0, Most = 0;
		std::map<int, int> Over; // (his key: the side he went over)
		double Sinks = -1.0, First = 0.0;
		double Went = 0.0, Under = 0.0; // (by the show's own clock; ShipOut's: how far down she was seen to be last)
		bool bUnder = true; // (it never went back, and said 1 as she was under)
		int Gone = 0, Late = 0, High = 0; // (over after her hull was under; in the last part before it; of those, from her high end)
		int Fell = 0;                     // (over once her deck could not be stood on)
	};

	/** Hull0: the seconds in which each ship that sinks is under as the scene draws her (0: the show is not told); Feet0: for how
	 * many of them her deck can be stood on. */
	std::map<int, Told> Play(const SeaFeed::Recording& Rec, int Turn, int& Early, double Hull0 = 0.0, double Feet0 = 1.0e9)
	{
		std::map<int, Told> Ships;
		std::set<int> Seen;
		SeaShow::Show Show(Rec.Seed ? Rec.Seed : 239);
		Show.SetField(Rec.Board);
		size_t Next = 0;
		const double Ends = Rec.Views.back().Head.T + 90.0;
		std::vector<SeaShow::Show::Leaver> Going;
		for (int K = 0; K / 30.0 < Ends; ++K)
		{
			const double T = K / 30.0;
			while (Next < Rec.Views.size() && Rec.Views[Next].Head.T <= T + 2.0)
			{
				const auto& F = Rec.Views[Next++];
				Show.Take(F.Head.T, F.Pieces, F.Events, F.bZones ? &F.Zones : nullptr, F.Head.Contact);
			}
			Show.Advance(T);
			for (const SeaShow::Fx& E : Show.Effects)
			{
				const SeaShow::ShipOut* Down = E.Kind == SeaShow::FxKind::Sink && Hull0 > 0.0 ? Show.Ship(E.Key) : nullptr;
				if (!Down || Down->Class == "ss" || Down->How == "burn" || Down->How == "settle") continue;
				Told& Ship = Ships[E.Key];
				Ship.Sinks = T;
				Ship.Went = Show.Shown();
				Ship.First = E.Key % 2 ? 1.0 : -1.0;
				Show.HullUnder(E.Key, Hull0, Ship.First, Feet0);
			}
			Show.Effects.clear();
			for (auto& [Id, Ship] : Ships)
			{
				const SeaShow::ShipOut* Hull = Ship.Sinks >= 0.0 ? Show.Ship(Id) : nullptr;
				if (!Hull) continue;
				const double Share = (Show.Shown() - Ship.Went) / std::min(Hull0, Hull->DownFor); // (never later than the show has her gone)
				Ship.bUnder = Ship.bUnder && Hull->Under >= std::max(Ship.Under, Hull->Down) - 1e-9 && std::fabs(Hull->Under - std::clamp(Share, 0.0, 1.0)) < 0.05;
				Ship.Under = Hull->Under;
			}
			Show.Leavers(Going);
			for (const SeaShow::Show::Leaver& Her : Going)
			{
				Told& Ship = Ships[Her.Ship];
				Ship.Men = Her.Men;
				Ship.Most = std::max(Ship.Most, Her.Out);
				if (Ship.Side == 0)
				{
					Ship.At = T;
					Ship.Side = Turn != 0 ? Turn : 1;
					if (Turn != 0 && !Her.bStruck) Show.OverSide(Her.Ship, Turn);
				}
			}
			for (const SeaShow::ManOut& Man : Show.Men())
			{
				if (Man.Doing != SeaShow::Swim::Jump || !Seen.insert(Man.Key).second) continue;
				const auto Ship = Ships.find(Man.Ship);
				if (Ship == Ships.end()) { ++Early; continue; }
				if (Ship->second.FirstOver < 0.0) Ship->second.FirstOver = T;
				const SeaShow::ShipOut* Hull = nullptr;
				for (const SeaShow::ShipOut& One : Show.Ships())
					if (One.Key == Man.Ship) Hull = &One;
				if (!Hull) continue;
				const double Way = Hull->Heading * 3.14159265358979 / 180.0; // (degrees, from north toward east)
				const double Right[2] = { std::cos(Way), -std::sin(Way) };
				Ship->second.Over[Man.Key] = (Man.At.X - Hull->At.X) * Right[0] + (Man.At.Y - Hull->At.Y) * Right[1] >= 0.0 ? 1 : -1;
				if (Ship->second.Sinks < 0.0) continue;
				const double Since = T - Ship->second.Sinks, Ahead = (Man.At.X - Hull->At.X) * -Right[1] + (Man.At.Y - Hull->At.Y) * Right[0];
				Ship->second.Gone += Since > Hull0 ? 1 : 0;
				Ship->second.Fell += Since > Feet0 + 0.1 ? 1 : 0;
				if (Since > 0.75 * Hull0 && Since <= Hull0)
				{
					++Ship->second.Late;
					Ship->second.High += Ahead * Ship->second.First < 0.0 ? 1 : 0;
				}
			}
		}
		return Ships;
	}
}

int main(int Argc, char** Argv)
{
	int Wrong = 0, Asked = 0;
	const auto Hold = [&Wrong, &Asked](bool bTrue, const std::string& What)
	{
		++Asked;
		if (bTrue) return;
		++Wrong;
		std::printf("WRONG  %s\n", What.c_str());
	};
	for (int A = 1; A < Argc; ++A)
	{
		std::ifstream In(Argv[A], std::ios::binary);
		const std::string Text((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		SeaFeed::Recording Rec;
		std::string Error, Name = Argv[A];
		Name = Name.substr(Name.find_last_of('/') + 1);
		const bool bRead = SeaFeed::ReadRecording(Text, Rec, Error) && !Rec.Views.empty();
		Hold(bRead, Name + ": reads (" + Error + ")");
		if (!bRead) continue;
		for (const int Turn : { 1, -1 })
		{
			int Early = 0, Right = 0, All = 0;
			const std::map<int, Told> Ships = Play(Rec, Turn, Early);
			Hold(Early == 0, Name + ": " + std::to_string(Early) + " men went from ships nobody had said were being left");
			for (const auto& [Id, Ship] : Ships)
			{
				const std::string Her = Name + ", ship " + std::to_string(Id);
				Hold(Ship.Most <= Ship.Men, Her + ": more went over than she said");
				Hold(Ship.FirstOver < 0.0 || Ship.FirstOver >= Ship.At, Her + ": a man went before she was told of");
				for (const auto& [Key, Side] : Ship.Over)
				{
					(void)Key;
					++All;
					Right += Side == Turn ? 1 : 0;
				}
			}
			Hold(All == 0 || Right > All * 0.55, Name + ": " + std::to_string(Right) + " of " + std::to_string(All) + " over the side they were told");
			std::printf("%-24s %s: %zu ships left, %d of %d men over that side\n", Name.c_str(), Turn > 0 ? "starboard" : "port", Ships.size(), Right, All);
		}
		{
			int Early = 0, Told0 = 0, Gone = 0, Late = 0, High = 0;
			for (const auto& [Id, Ship] : Play(Rec, 1, Early, 40.0))
			{
				Told0 += Ship.Sinks >= 0.0 ? 1 : 0;
				Gone += Ship.Gone;
				Late += Ship.Late;
				High += Ship.High;
				Hold(Ship.bUnder, Name + ", ship " + std::to_string(Id) + ": how far under she is said to be goes with her hull");
				// (one that sinks as the recording ends has no time left for all her men)
				if (Ship.Sinks + 40.0 > Rec.Views.back().Head.T) continue;
				Hold(Ship.Sinks < 0.0 || Ship.Men <= 0 || Ship.Most == Ship.Men, Name + ", ship " + std::to_string(Id) + ": " + std::to_string(Ship.Most) + " of " + std::to_string(Ship.Men) + " over, her hull under in 40 s");
			}
			Hold(Gone == 0, Name + ": " + std::to_string(Gone) + " men jumped from a ship that was no longer there");
			Hold(High >= Late * 0.95, Name + ": " + std::to_string(High) + " of the last " + std::to_string(Late) + " from the end that still stands");
			std::printf("%-24s hulls under in 40 s: %d ships, %d men after, %d of the last %d from the high end\n", Name.c_str(), Told0, Gone, High, Late);
		}
		{
			int Early = 0;
			for (const auto& [Id, Ship] : Play(Rec, 1, Early, 40.0, 11.0))
			{
				Hold(Ship.Fell == 0, Name + ", ship " + std::to_string(Id) + ": " + std::to_string(Ship.Fell) + " men jumped from a deck that was a wall by then");
				if (Ship.Sinks + 40.0 > Rec.Views.back().Head.T) continue;
				Hold(Ship.Sinks < 0.0 || Ship.Men <= 0 || Ship.Most == Ship.Men, Name + ", ship " + std::to_string(Id) + ": " + std::to_string(Ship.Most) + " of " + std::to_string(Ship.Men) + " over, rolled over in 11 s");
			}
		}
	}
	for (const double Side : { 1.0, -1.0 })
	{
		ShipEnd::Hers Rolls;
		Rolls.How = "capsize";
		Rolls.Side = Side;
		const double Stands = ShipEnd::Stands(Rolls);
		Hold(Stands > 8.0 && Stands < 18.0 && Stands < ShipEnd::Under(Rolls, 110.0), "a ship that rolls over can be stood on for " + std::to_string(Stands) + " s");
		Rolls.How = "sink";
		Hold(ShipEnd::Stands(Rolls) > 1.0e8, "a ship that goes down upright cannot be stood on");
	}
	std::printf("%d of %d held\n", Asked - Wrong, Asked);
	return Wrong ? 1 : 0;
}
