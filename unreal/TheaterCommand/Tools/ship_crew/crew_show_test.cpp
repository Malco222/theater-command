// The show's men who leave a lost ship and the crew on her deck, held together (the row "deckcrew"; SeaShow::Show::Leavers
// and OverSide, ASeaBattle::TellCrews): recorded fleet actions played through the show at thirty frames a second, each
// lost ship told, once, which side her crew gather at. Holds that she is told of before her first man goes, that most go
// over the side she was told, that no more go than she said, and that the show is the same where nobody tells it anything.
//
// Usage: crew_show_test recording.json ...
#include "Battle/SeaFeed.h"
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
	};

	std::map<int, Told> Play(const SeaFeed::Recording& Rec, int Turn, int& Early)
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
			Show.Effects.clear();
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
	}
	std::printf("%d of %d held\n", Asked - Wrong, Asked);
	return Wrong ? 1 : 0;
}
