// Smoke that comes out of a ship's real openings (Battle/ShipOpenings; the owner, 25 December 2026: "Shouldn't smoke be
// coming out of the windows? It's not just coming out a random side of the ship"). Held here, over the game's own table
// (Content/Data/Battle/ship-openings.json) and every ship's packed model:
//
//  1. the file reads, has every fine ship, and a spoilt one is refused and leaves the table as it was;
//  2. each opening lies on her model, in the game's own frame: a porthole's middle on glass, a door's on her door paint or
//     an open doorway's black, and each faces outward and stands over the water; and it knows the steel over it;
//  3. a hit gives the hole first and then openings of her own near it, on the hand that was struck, later and thinner the
//     farther off; a torpedo's hole is under water and does not smoke; a light shell makes none; the same hit always the
//     same, another one another; a ship that is not in the table the hole alone;
//  4. nearly every heavy hit on a warship's decks finds a way out for its smoke;
//  5. a fire along her takes openings on both hands, a carrier's lifts and hangar first, and none on top of another;
//  6. what it costs.

#include "Battle/LandJson.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipOpenings.h"

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <string>
#include <vector>

namespace
{
	int Bad = 0;
	void Check(bool bGood, const std::string& What)
	{
		std::printf("%s %s\n", bGood ? "ok  " : "BAD ", What.c_str());
		Bad += bGood ? 0 : 1;
	}

	bool Model(const std::string& Path, ShipFineCore::Mesh& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		const std::vector<uint8_t> File((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		uint32_t Unpacked = 0;
		const size_t From = ShipFineCore::PackedHead(File.data(), File.size(), Unpacked);
		if (From == 0)
		{
			return false;
		}
		std::vector<uint8_t> Raw(Unpacked);
		uLongf Long = Unpacked;
		return uncompress(Raw.data(), &Long, File.data() + From, static_cast<uLong>(File.size() - From)) == Z_OK && Long == Unpacked && ShipFineCore::Read(Raw.data(), Raw.size(), Out);
	}

	double Apart(const ShipOpenings::Opening& A, const ShipOpenings::Opening& B)
	{
		return std::hypot(A.X - B.X, A.Y - B.Y, A.Z - B.Z);
	}
	bool Same(const ShipOpenings::Opening& A, const ShipOpenings::Opening& B)
	{
		return A.X == B.X && A.Y == B.Y && A.Z == B.Z && A.What == B.What;
	}
}

int main(int Count, char** Words)
{
	using namespace ShipOpenings;
	const std::string Root = Count > 1 ? Words[1] : ".";
	std::string Text, Why;
	Table Hers;
	Check(LandJson::ReadFile(Root + "/Content/Data/Battle/ship-openings.json", Text) && Hers.Read(Text, Why), "the game's table reads " + Why);
	bool bRefused = true;
	for (const char* Spoilt : { "", "{", "{\"kinds\":[\"window\"],\"ships\":{}}", "{\"kinds\":[\"chimney\"],\"ships\":{\"A\":[]}}", "{\"kinds\":[\"window\"],\"ships\":{\"A\":[[0,1,2]]}}",
		"{\"kinds\":[\"window\"],\"ships\":{\"A\":[[3,1,2,3,4,5,6,7,8]]}}", "{\"kinds\":[\"window\"],\"ships\":{\"A\":[[0,1,2,3,4,5,6]]}}" })
	{
		std::string Said;
		bRefused = bRefused && !Hers.Read(Spoilt, Said) && !Said.empty() && Hers.Of("Akagi");
	}
	Check(bRefused, "a spoilt file is refused with a word why, and the table stays");

	// ---- 2. On her model.
	const std::vector<std::string> Ships = { "Akagi", "Arizona", "Battleship", "Battleship_FRA", "Battleship_GER", "Battleship_ITA", "Battleship_SOV", "Battleship_UK", "Carrier",
		"Cruiser", "Cruiser_FRA", "Cruiser_GER", "Cruiser_ITA", "Cruiser_JAP", "Cruiser_SOV", "Cruiser_UK", "Cruiser_USA", "Destroyer", "Destroyer_FRA", "Destroyer_GER",
		"Destroyer_ITA", "Destroyer_JAP", "Destroyer_SOV", "Destroyer_UK", "Destroyer_USA", "Essex", "Freighter", "Hiryu", "Iowa", "Kaga", "Shokaku", "Soryu", "Submarine",
		"Submarine_FRA", "Submarine_GER", "Submarine_ITA", "Submarine_JAP", "Submarine_SOV", "Submarine_UK", "Submarine_USA", "Tanker", "Troopship", "Yamato", "Yorktown" };
	size_t Has = 0, All = 0, Off = 0, Inward = 0, Low = 0;
	double Worst = 0.0;
	for (const std::string& Name : Ships)
	{
		const std::vector<Opening>* Of = Hers.Of(Name);
		Has += Of ? 1 : 0;
		ShipFineCore::Mesh Mesh;
		std::string About;
		LandJson::Json Facts;
		const std::string Fine = Root + "/Content/Models/Ships/Fine/" + Name;
		if (!Of || !Model(Fine + ".near.shp", Mesh) || !LandJson::ReadFile(Fine + ".json", About) || !LandJson::Parse(About, Facts, Why))
		{
			Check(false, Name + ": her openings and her model read");
			continue;
		}
		std::set<int> Glass, Doors;
		for (size_t K = 0; K < Facts["paint_names"].Count(); ++K)
		{
			const std::string& Paint = Facts["paint_names"].At(K).Str();
			if (Paint == "glass")
			{
				Glass.insert(static_cast<int>(K));
			}
			if (Paint == "door" || Paint == "black" || Paint == "seam")
			{
				Doors.insert(static_cast<int>(K));
			}
		}
		std::vector<size_t> Panes, Leaves;
		for (size_t P = 0; P < Mesh.Points; ++P)
		{
			if (Glass.count(Mesh.Paint[P]))
			{
				Panes.push_back(P);
			}
			if (Doors.count(Mesh.Paint[P]))
			{
				Leaves.push_back(P);
			}
		}
		// (a carrier's island stands at her side, and its inner wall faces her flight deck)
		double Flight = 1.0e9;
		for (const Opening& One : *Of)
		{
			Flight = One.What == Kind::Lift ? std::min(Flight, One.Z) : Flight;
		}
		for (const Opening& One : *Of)
		{
			++All;
			Low += One.Z < 1.0 ? 1 : 0;
			Inward += One.Z < Flight && One.WayZ < 0.5 && std::fabs(One.WayY) > 0.6 && std::fabs(One.Y) > 0.6 * Mesh.Most[1] && One.WayY * One.Y < 0.0 ? 1 : 0;
			if (One.What == Kind::HangarEnd)
			{
				continue; // (no steel of its own: the room under the flight deck)
			}
			double Near = 1.0e9;
			for (const size_t P : One.What == Kind::Window ? Panes : Leaves)
			{
				const double Dx = Mesh.At[3 * P] - One.X, Dy = Mesh.At[3 * P + 1] - One.Y, Dz = Mesh.At[3 * P + 2] - One.Z;
				Near = std::min(Near, Dx * Dx + Dy * Dy + Dz * Dz);
			}
			// (to its rim, no farther than half of its own breadth and height)
			const double Over = std::sqrt(Near) - 0.5 * std::hypot(One.Wide, One.High);
			Worst = std::max(Worst, Over);
			Off += Over > 0.15 ? 1 : 0;
		}
	}
	Check(Has == Ships.size(), "every one of the " + std::to_string(Ships.size()) + " fine ships is in it");
	std::printf("     %zu openings; the farthest from its own paint %.2f m past its rim; %zu face inward, %zu under a metre over the water\n", All, Worst, Inward, Low);
	Check(All > 6000 && Off == 0 && Inward == 0 && Low == 0, "each lies on its own paint on her model, faces outward and stands over the water");

	// ---- 2b. What her smoke has to climb past: under a flight deck as far up as the deck and out round its edge, on a ship
	// without one to the top of the wall it is in, which stands out no farther than a gallery.
	bool bLimits = true;
	int Under = 0, Reaches = 0, Farther = 0, Walls = 0, Level = 0;
	for (const std::string& Name : Ships)
	{
		double Flight = 0.0;
		for (const Opening& One : *Hers.Of(Name))
		{
			Flight = One.What == Kind::Lift ? std::max(Flight, One.Z) : Flight;
		}
		for (const Opening& One : *Hers.Of(Name))
		{
			bLimits = bLimits && One.Over >= 0.0 && One.Over < 20.0 && One.Out >= 0.0 && One.Out <= (One.What == Kind::HangarEnd ? 27.0 : 9.0);
			Level += (One.WayZ > 0.5 || (std::fabs(One.WayX) > 0.75 && One.What != Kind::HangarEnd)) && (One.Over > 0.0 || One.Out > 0.0) ? 1 : 0;
			if (One.What != Kind::Shutter && One.What != Kind::Window)
			{
				continue;
			}
			const bool bUnder = Flight > 0.0 && One.Z < Flight - 2.0 && std::fabs(One.WayY) > 0.95 && One.WayY * One.Y > 0.0 && std::fabs(One.X) < 60.0 && Flight - One.Z < 12.0;
			Under += bUnder ? 1 : 0;
			Reaches += bUnder && One.Z + One.Over > Flight - 1.0 ? 1 : 0;
			Farther += bUnder && One.Out > 0.5 ? 1 : 0;
			Walls += Flight == 0.0 && One.Out > 4.0 ? 1 : 0;
		}
	}
	std::printf("     %d openings under a flight deck: %d have her side up to it, %d something that stands out over them; %d on other ships with more than 4 m over them\n", Under, Reaches, Farther, Walls);
	Check(bLimits && Level == 0 && Under > 500 && Reaches > 0.9 * Under && Farther > 0.8 * Under && Walls < 250, "each knows how far her side goes on over it, and stands out");

	// ---- 3. A hit.
	bool bHole = true, bOwn = true, bHand = true, bOrder = true, bRange = true, bRoom = true, bSteady = true;
	int Other = 0, Tried = 0;
	double NearShare = 0.0, FarShare = 0.0;
	int NearN = 0, FarN = 0;
	for (const std::string& Name : Ships)
	{
		if (!Hers.Of(Name))
		{
			continue;
		}
		const std::vector<Opening>& Own = *Hers.Of(Name);
		double End = 10.0;
		for (const Opening& One : Own)
		{
			End = std::max(End, std::fabs(One.X));
		}
		for (uint32_t K = 0; K < 60; ++K)
		{
			Blow By;
			By.Seed = 7919u * K;
			By.X = End * (0.9 * std::sin(1.7 * K));
			const bool bSide = K % 3 == 0;
			By.Y = bSide ? (K % 2 ? 9.0 : -9.0) : 3.0 * std::sin(2.9 * K);
			By.Z = bSide ? 4.0 : 9.0;
			By.WayY = bSide ? (By.Y > 0.0 ? 2.0 : -2.0) : 0.0;
			By.WayZ = bSide ? 0.0 : 1.0;
			By.Row = K % 4 == 0 ? "bomb500" : K % 4 == 1 ? "bomb250" : K % 4 == 2 ? "how150" : "how105";
			const std::vector<Opening> Out = Hers.Struck(Name, By), Again = Hers.Struck(Name, By);
			++Tried;
			const auto Twin = [](const Opening& A, const Opening& B) { return Same(A, B) && A.After == B.After && A.Share == B.Share; };
			bHole = bHole && !Out.empty() && Out[0].What == Kind::Hole && Out[0].X == By.X && Out[0].Z == By.Z && Out[0].After == 0.0 && Out[0].Share == 1.0 && (!bSide || std::fabs(Out[0].WayY) == 1.0);
			bSteady = bSteady && std::equal(Out.begin(), Out.end(), Again.begin(), Again.end(), Twin);
			Blow Next = By;
			Next.Seed += 1;
			const std::vector<Opening> Differs = Hers.Struck(Name, Next);
			Other += Out.size() > 1 && !std::equal(Out.begin(), Out.end(), Differs.begin(), Differs.end(), Twin) ? 1 : 0;
			Tried -= Out.size() > 1 ? 0 : 1;
			for (size_t I = 1; I < Out.size(); ++I)
			{
				const Opening& One = Out[I];
				bOwn = bOwn && std::any_of(Own.begin(), Own.end(), [&](const Opening& Is) { return Same(Is, One); });
				bHand = bHand && !(bSide && std::fabs(One.Y) > 2.0 && One.Y * By.Y < 0.0);
				bOrder = bOrder && One.After >= Out[I - 1].After && One.After > 0.4;
				bRange = bRange && One.Share >= 0.25 && One.Share <= 1.0 && One.After < 20.0;
				for (size_t J = 1; J < I; ++J)
				{
					bRoom = bRoom && Apart(One, Out[J]) > 1.6;
				}
				const bool bNear = Apart(One, Out[0]) < 6.0;
				(bNear ? NearShare : FarShare) += One.Share;
				++(bNear ? NearN : FarN);
			}
		}
	}
	Check(bHole, "a hit's own hole is first, where it was struck, and smokes at once");
	Check(bOwn && bHand && bRoom, "then openings of her own, on the hand that was struck, none on top of another");
	Check(bOrder && bRange && NearN > 0 && FarN > 0 && NearShare / NearN > FarShare / FarN + 0.1, "one after another, and thinner far off");
	Check(bSteady && Other > 0.95 * Tried, "the same hit gives the same smoke, and another one another");
	Blow Fish;
	Fish.Row = "torpedo";
	Fish.X = 10.0;
	Fish.Y = -14.0;
	Fish.Z = -1.3;
	Fish.WayY = -1.0;
	Fish.WayZ = 0.0;
	const std::vector<Opening> Drowned = Hers.Struck("Battleship_GER", Fish);
	Check(Drowned.size() >= 4 && std::all_of(Drowned.begin(), Drowned.end(), [](const Opening& One) { return One.What != Kind::Hole && One.Z > 1.0 && One.Y <= 2.0; }), "a torpedo's hole is under water: the smoke comes out of what is open over it");
	Blow Small;
	Small.Row = "light";
	Blow Lost;
	Lost.X = std::numeric_limits<double>::quiet_NaN();
	Check(Hers.Struck("Akagi", Small).empty() && Hers.Struck("Akagi", Lost).empty(), "a light shell, and a place that is none, make no smoke");
	Check(Hers.Struck("Haruna", Blow()).size() == 1 && Hers.Along("Haruna", -100.0, 100.0, 1).empty(), "a ship that is not in the table has the hole alone");

	// ---- 4. How often a heavy hit finds a way out, on every ship but the submarines.
	int Hits = 0, Ways = 0;
	for (const std::string& Name : Ships)
	{
		if (Name.rfind("Submarine", 0) == 0 || !Hers.Of(Name))
		{
			continue;
		}
		double End = 0.0;
		for (const Opening& One : *Hers.Of(Name))
		{
			End = std::max(End, std::fabs(One.X));
		}
		for (uint32_t K = 0; K < 200; ++K)
		{
			Blow By;
			By.Seed = K;
			By.X = 0.85 * End * (2.0 * (K + 0.5) / 200.0 - 1.0);
			By.Z = 7.0;
			++Hits;
			Ways += Hers.Struck(Name, By).size() >= 3 ? 1 : 0;
		}
	}
	std::printf("     of %d quarter-ton hits along 36 ships' decks %.1f in a hundred smoke out of two openings or more besides the hole\n", Hits, 100.0 * Ways / Hits);
	Check(Ways > 0.93 * Hits, "nearly every heavy hit finds a way out for its smoke");

	// ---- 5. A fire along her.
	const std::vector<Opening> Fire = Hers.Along("Akagi", 100.0, -100.0, 5);
	int Right = 0, Left = 0, Rooms = 0;
	bool bClear = true;
	double From = 1.0e9, To = -1.0e9;
	for (size_t K = 0; K < Fire.size(); ++K)
	{
		if (K < 14)
		{
			Right += Fire[K].Y < -3.0 ? 1 : 0;
			Left += Fire[K].Y > 3.0 ? 1 : 0;
			Rooms += Fire[K].What != Kind::Window ? 1 : 0;
			From = std::min(From, Fire[K].X);
			To = std::max(To, Fire[K].X);
		}
		for (size_t J = 0; J < K; ++J)
		{
			bClear = bClear && Apart(Fire[K], Fire[J]) > 1.6;
		}
	}
	std::printf("     Akagi afire: %zu openings; of the first 14 %d are rooms and doors, %d to starboard, %d to port, over %.0f m of her\n", Fire.size(), Rooms, Right, Left, To - From);
	Check(Fire.size() > 60 && bClear && Rooms >= 12 && Right >= 3 && Left >= 3 && To - From > 130.0 && (Fire[0].What == Kind::Lift || Fire[0].What == Kind::HangarEnd),
		"a fire along a carrier takes her lifts and hangar first, both hands, over her whole length");
	const std::vector<Opening> Part = Hers.Along("Akagi", 10.0, 40.0, 5);
	Check(!Part.empty() && std::all_of(Part.begin(), Part.end(), [](const Opening& One) { return One.X >= 10.0 && One.X <= 40.0; }), "and only what lies on the stretch that burns");

	// ---- 6. What it costs.
	const auto T0 = std::chrono::steady_clock::now();
	size_t Sum = 0;
	for (uint32_t K = 0; K < 500; ++K)
	{
		Blow By;
		By.Seed = K;
		By.X = 0.1 * K - 25.0;
		By.Z = 12.0;
		By.Row = "bomb500";
		Sum += Hers.Struck("Akagi", By).size();
	}
	const double Each = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count() / 500.0;
	std::printf("     a half-ton hit on Akagi asks for %.3f ms (%zu openings in all)\n", Each, Sum);
	Check(Each < 2.0, "a hit costs next to nothing");
	std::printf("%s: %d bad\n", Bad ? "FAILED" : "ship_openings_test passed", Bad);
	return Bad ? 1 : 0;
}
