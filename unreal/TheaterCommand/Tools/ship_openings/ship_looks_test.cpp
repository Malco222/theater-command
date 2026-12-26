// The smoke that a hit sends out of a ship's openings, as the game's own file lays it (Battle/ShipLooks.cpp, compiled here over
// small stand-ins for the engine, shim/, and a kit that only remembers what it is told). Over three finer ships' real models and
// the game's own looks and openings, held here:
//
//  1. a heavy shell's hit: every smoke begins at an opening of hers or at the hole the shell went in by, faces out from her and
//     none stands on blank plate;
//  2. each is moved once a frame with the ship as she steams, turns and leans, to its own place on her, and no longer than it
//     smokes;
//  3. a torpedo's: out of its hole at the waterline, on the side that was struck, and no smoke hung over her deck's edge;
//  4. no more at once than she and the scene have room for;
//  5. what the sea covers goes out;
//  6. an older ship, a kit whose recipe has no row for it, and a light shell: none, and the hole smokes as it did.

#include "Battle/LandJson.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipLooks.h"
#include "Battle/ShipOpenings.h"
#include "Effects/BattleEffects.h"
#include "Misc/Paths.h"

#include <zlib.h>

#include <fstream>
#include <iterator>
#include <set>

namespace
{
	int Bad = 0;
	void Check(bool bGood, const std::string& What)
	{
		std::printf("%s %s\n", bGood ? "ok  " : "BAD ", What.c_str());
		Bad += bGood ? 0 : 1;
	}

	struct Her
	{
		FString Name;
		FString Class;
		ShipDecks::Grid Decks;
		double Long = 0.0, Beam = 0.0, High = 0.0;
	};
	bool Load(const std::string& Root, const char* Name, const char* Class, Her& Out)
	{
		std::ifstream In(Root + "/Content/Models/Ships/Fine/" + Name + ".near.shp", std::ios::binary);
		const std::vector<uint8_t> File((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
		uint32_t Unpacked = 0;
		const size_t From = ShipFineCore::PackedHead(File.data(), File.size(), Unpacked);
		std::vector<uint8_t> Raw(Unpacked);
		uLongf Long = Unpacked;
		ShipFineCore::Mesh Mesh;
		if (From == 0 || uncompress(Raw.data(), &Long, File.data() + From, static_cast<uLong>(File.size() - From)) != Z_OK || !ShipFineCore::Read(Raw.data(), Raw.size(), Mesh))
		{
			return false;
		}
		Out.Name = Name;
		Out.Class = Class;
		Out.Decks = ShipDecks::Of(Mesh.At.data(), Mesh.Points, Mesh.Index.data(), Mesh.Index.size());
		Out.Long = Mesh.Most[0] - Mesh.Least[0];
		Out.Beam = Mesh.Most[1] - Mesh.Least[1];
		Out.High = Mesh.Most[2];
		return Out.Decks.Good();
	}

	constexpr double Unit = 100.0; // (world units a metre)
	/** Where she lies at a time: under way on a turning course, rolling. */
	FShipLie LieAt(const Her& Ship, double Now, bool bStill)
	{
		FShipLie Lie;
		Lie.Long = Ship.Long;
		Lie.Beam = Ship.Beam;
		Lie.High = Ship.High;
		Lie.UnitsPerMetre = Unit;
		Lie.Decks = &Ship.Decks;
		Lie.Model = &Ship.Name;
		Lie.bSteel = true;
		if (!bStill)
		{
			Lie.Yaw = 20.0 + 1.5 * Now;
			Lie.Roll = 4.0 * std::sin(0.5 * Now);
			Lie.Pitch = 0.8 * std::sin(0.4 * Now);
			const double Way = Lie.Yaw * 3.14159265358979323846 / 180.0;
			Lie.Base = FVector(-1200.0 * Now * std::cos(Way), -1200.0 * Now * std::sin(Way), 0.0); // (her bow is toward -X)
		}
		return Lie;
	}
	/** A world place in her own frame, metres. */
	FVector Mine(const FShipLie& Lie, const FVector& At)
	{
		const FQuat Turn = FRotator(Lie.Pitch, Lie.Yaw, Lie.Roll).Quaternion();
		return FQuat{ -Turn.Q, Turn.W }.RotateVector((At - Lie.Base) / Unit);
	}
	FVector MineWay(const FShipLie& Lie, const FVector& Way)
	{
		const FQuat Turn = FRotator(Lie.Pitch, Lie.Yaw, Lie.Roll).Quaternion();
		return FQuat{ -Turn.Q, Turn.W }.RotateVector(Way);
	}
	/** How far a place is from the nearest of her openings that faces the same way. */
	double Off(const std::vector<ShipOpenings::Opening>& All, const FVector& At, const FVector& Way)
	{
		double Least = 1.0e9;
		for (const ShipOpenings::Opening& One : All)
		{
			if (One.WayX * Way.X + One.WayY * Way.Y + One.WayZ * Way.Z > 0.99)
			{
				Least = std::min(Least, FVector::Dist(At, FVector(One.X, One.Y, One.Z)));
			}
		}
		return Least;
	}
}

int main(int Count, char** Words)
{
	const std::string Root = Count > 1 ? Words[1] : ".";
	FPaths::Content = Root + "/Content";
	Her Ships[3];
	Check(Load(Root, "Akagi", "cv", Ships[0]) && Load(Root, "Cruiser_USA", "ca", Ships[1]) && Load(Root, "Destroyer", "dd", Ships[2]), "a carrier, a cruiser and a destroyer read");
	std::string Text, Why;
	ShipOpenings::Table Table;
	Check(LandJson::ReadFile(Root + "/Content/Data/Battle/ship-openings.json", Text) && Table.Read(Text, Why), "and their openings");
	constexpr double Frame = 1.0 / 30.0;

	// ---- 1 and 2. Heavy shells, on ships under way.
	size_t Began = 0, OwnOnes = 0, Holes = 0, Blank = 0, Inward = 0, Late = 0, Misplaced = 0, Hits = 0, Bare = 0, Slow = 0;
	double Farthest = 0.0;
	for (Her& Ship : Ships)
	{
		const std::vector<ShipOpenings::Opening>& Own = *Table.Of(*Ship.Name);
		for (int K = 0; K < 24; ++K)
		{
			FShipLooks Looks;
			FBattleEffects Kit;
			Looks.Begin(static_cast<uint64>(77 + 13 * K));
			const double Side = K % 2 ? 1.0 : -1.0;
			std::set<int32> Known;
			std::map<int32, double> Start;
			auto LieOf = [&](double Now) { return [&Ship, Now](int32, FShipLie& Lie) { Lie = LieAt(Ship, Now, false); return true; }; };
			for (int F = 0; F < 30 * 75; ++F)
			{
				const double Now = F * Frame;
				if (F == 3)
				{
					Looks.Hit(7, Ship.Class, "shell_heavy", false, 0.4, Now, FString(), Side);
				}
				const std::map<int32, FBattleEffects::FMoved> Before = Kit.Moved;
				Looks.Advance(Now, &Kit, LieOf(Now));
				const FShipLie Lie = LieAt(Ship, Now, false);
				for (const auto& [Id, Mouth] : Kit.Mouths)
				{
					if (Known.insert(Id).second)
					{
						Start[Id] = Now;
						++Began;
						const FVector At = Mine(Lie, Mouth.At), Way = MineWay(Lie, Mouth.Way);
						const double Far = Off(Own, At, Way);
						ShipDecks::Place Plate;
						const bool bOwn = Far < 0.01;
						const bool bTorn = !bOwn && ShipDecks::Plating(Ship.Decks, At.X, At.Z, Side, Plate) && std::fabs(Plate.Y - At.Y) < 0.3 && Way.Y * Side > 0.99;
						OwnOnes += bOwn ? 1 : 0;
						Holes += bTorn ? 1 : 0;
						Blank += bOwn || bTorn ? 0 : 1;
						// (a carrier's island stands at her side, and its inner wall faces her flight deck)
						Inward += !(Ship.Class == "cv" && At.Z > 20.0) && Way.Z < 0.5 && std::fabs(Way.Y) > 0.6 && std::fabs(At.Y) > 0.35 * Ship.Beam && Way.Y * At.Y < 0.0 ? 1 : 0;
					}
					const auto Is = Kit.Moved.find(Id);
					const auto Was = Before.find(Id);
					const double Ends = Start[Id] + Mouth.After + Mouth.Seconds;
					const int Times = (Is == Kit.Moved.end() ? 0 : Is->second.Times) - (Was == Before.end() ? 0 : Was->second.Times);
					if (Now > Start[Id] && Now < Ends - Frame && !Kit.Ended.count(Id))
					{
						Slow += Times == 1 ? 0 : 1;
						const FShipLie There = LieAt(Ship, Start[Id], false);
						const double Drift = Is == Kit.Moved.end() ? 1.0e9 : FVector::Dist(Mine(Lie, Is->second.At), Mine(There, Mouth.At));
						Farthest = std::max(Farthest, Drift);
						Misplaced += Drift > 0.01 || FVector::Dot(MineWay(Lie, Is->second.Way), MineWay(There, Mouth.Way)) < 0.9999 || std::sqrt(Is->second.Goes.SizeSquared()) < 700.0 ? 1 : 0;
					}
					Late += Now > Ends + 2.0 * Frame && Times > 0 ? 1 : 0;
				}
			}
			const bool bBurst = std::any_of(Kit.Bursts.begin(), Kit.Bursts.end(), [&](const auto& One) { return Kit.WoundFor(One.first) > 0.0; });
			Hits += bBurst ? 1 : 0;
			Bare += !Kit.Wounds.empty() && Kit.Mouths.empty() ? 1 : 0; // (a near miss bursts in the sea)
		}
	}
	std::printf("     %zu heavy shells burst: %zu smokes began, %zu out of her own openings, %zu out of the hole the shell went in by\n", Hits, Began, OwnOnes, Holes);
	Check(Hits > 40 && Began > 4 * Hits && Holes > 0 && Blank == 0 && Inward == 0 && Bare == 0, "every one begins at an opening of hers or that hole, and faces out from her: " + std::to_string(Blank) + " on blank plate, " + std::to_string(Inward) + " inward, " + std::to_string(Bare) + " hits without any");
	Check(Misplaced == 0 && Slow == 0, "and rides on her as she steams, turns and rolls, moved once a frame: " + std::to_string(Farthest * 1000.0) + " mm off its place at most");
	Check(Late == 0, "and is left alone when its time is over");

	// ---- 3. Torpedoes.
	size_t Fish = 0, AtSea = 0, WrongSide = 0, Hung = 0;
	for (Her& Ship : Ships)
	{
		for (int K = 0; K < 12; ++K)
		{
			FShipLooks Looks;
			FBattleEffects Kit;
			Looks.Begin(static_cast<uint64>(5 + 31 * K));
			const double Side = K % 2 ? 1.0 : -1.0;
			Looks.Hit(3, Ship.Class, "torpedo", false, 0.5, 0.0, FString(), Side);
			for (int F = 0; F < 60; ++F)
			{
				Looks.Advance(F * Frame, &Kit, [&](int32, FShipLie& Lie) { Lie = LieAt(Ship, 0.0, true); return true; });
			}
			bool bHole = false;
			for (const auto& [Id, Mouth] : Kit.Mouths)
			{
				const FVector At = Mouth.At / Unit;
				bHole = bHole || (At.Z < 2.0 && Mouth.Wide > 4.0f && At.Y * Side > 0.0 && std::fabs(Mouth.Way.Y - Side) < 1.0e-6);
				// (one that burst up through her deck smokes there and fills both sides)
				WrongSide += Kit.Wounds.empty() && At.Y * Side < -2.0 && Mouth.Way.Z < 0.5 ? 1 : 0;
			}
			for (const auto& [Id, At] : Kit.Wounds)
			{
				// (its own burst inside her may leave a hole in her deck; none stands over her side)
				Hung += std::fabs(std::fabs(At.Y / Unit) - 0.42 * Ship.Beam) < 0.01 ? 1 : 0;
			}
			Fish += Kit.Bursts.empty() ? 0 : 1;
			AtSea += bHole ? 1 : 0;
		}
	}
	std::printf("     %zu torpedoes: %zu smoke out of their hole at the waterline\n", Fish, AtSea);
	Check(Fish > 20 && AtSea >= Fish && WrongSide == 0 && Hung == 0, "a torpedo's smoke comes out of its hole and what is open over it, on the side that was struck");

	// ---- 4, 5 and 6.
	{
		FShipLooks Looks;
		FBattleEffects Kit;
		Looks.Begin(11);
		int32 Most = 0, MostOne = 0;
		double Drop = 0.0;
		std::map<int32, int32> Moves;
		auto Lie0 = [&](int32 Id, FShipLie& Lie) { Lie = LieAt(Ships[Id % 3], 0.0, true); Lie.Base.X = 40000.0 * Id; Lie.SeaZ = Drop; return true; };
		for (int F = 0; F < 30 * 20; ++F)
		{
			if (F < 300 && F % 15 == 0)
			{
				const int32 Id = (F / 15) % 6;
				Looks.Hit(Id, Ships[Id % 3].Class, "shell_heavy", false, 0.3, F * Frame);
			}
			const std::map<int32, FBattleEffects::FMoved> Before = Kit.Moved;
			Looks.Advance(F * Frame, &Kit, Lie0);
			int32 All = 0;
			std::map<int32, int32> Each;
			for (const auto& [Id, Is] : Kit.Moved)
			{
				const auto Was = Before.find(Id);
				if (Was != Before.end() && Is.Times > Was->second.Times && !Kit.Ended.count(Id))
				{
					++All;
					++Each[static_cast<int32>(std::floor(Is.At.X / 40000.0 + 0.5))];
				}
			}
			Most = std::max(Most, All);
			for (const auto& One : Each)
			{
				MostOne = std::max(MostOne, One.second);
			}
		}
		std::printf("     twenty hits on six ships: %d openings smoke at once, %d on one ship\n", Most, MostOne);
		Check(Most > 12 && Most <= FShipLooks::MostMouthsAll && MostOne >= 4 && MostOne <= FShipLooks::MostMouths, "no more at once than she and the scene have room for");
		const size_t Out = Kit.Ended.size();
		Drop = 6000.0;
		const std::map<int32, FBattleEffects::FMoved> Then = Kit.Moved;
		Looks.Advance(20.0, &Kit, Lie0);
		Looks.Advance(20.1, &Kit, Lie0);
		size_t Still = 0;
		for (const auto& [Id, Is] : Kit.Moved)
		{
			Still += Then.count(Id) && Is.Times > Then.at(Id).Times && !Kit.Ended.count(Id) ? 1 : 0;
		}
		Check(Kit.Ended.size() > Out && Still == 0, "what the sea has covered goes out");
	}
	{
		// Where she burns, for a camera that would stand on her deck: her own fires, how wide they are, and only while they flame.
		FShipLooks Looks;
		FBattleEffects Kit;
		Looks.Begin(77);
		const FShipLie Lie = LieAt(Ships[1], 0.0, true);
		Looks.Light(1, Lie, -0.2, 8.0, 30.0, 0.0, &Kit, false);
		Looks.Light(2, Lie, 0.1, 5.0, 30.0, 0.0, &Kit, false);
		TArray<FVector4> Hers, Later;
		Looks.FiresAt(1, 10.0, Hers);
		Looks.FiresAt(1, 31.0, Later);
		const FVector Seat = FShipLooks::FireSeat(Lie, -0.2, 8.0);
		Check(Hers.Num() == 1 && Later.Num() == 0 && FVector::Dist(FVector(Hers[0].X, Hers[0].Y, Hers[0].Z), Seat) < 0.01 && Hers[0].W == 8.0, "she says where she burns and how wide, and nothing once the flames are out");
	}
	auto After = [&](const char* Strike, bool bRow, bool bOlder)
	{
		std::pair<size_t, size_t> Sum;
		for (int K = 0; K < 12; ++K)
		{
			FShipLooks Looks;
			FBattleEffects Kit;
			Kit.bHullSmoke = bRow;
			Looks.Begin(static_cast<uint64>(900 + K));
			Looks.Hit(1, Ships[1].Class, Strike, false, 0.4, 0.0);
			for (int F = 0; F < 60; ++F)
			{
				Looks.Advance(F * Frame, &Kit, [&](int32, FShipLie& Lie) { Lie = LieAt(Ships[1], 0.0, true); Lie.Model = bOlder ? nullptr : Lie.Model; return true; });
			}
			Sum.first += Kit.Mouths.size();
			Sum.second += Kit.Wounds.size();
		}
		return Sum;
	};
	const auto Whole = After("shell_heavy", true, false), NoRow = After("shell_heavy", false, false), Older = After("shell_heavy", true, true), Fishes = After("torpedo", false, false);
	Check(Whole.first > 12 && NoRow.first == 0 && Older.first == 0 && NoRow.second == Whole.second && Older.second == Whole.second && Whole.second > 6 && Fishes.first == 0 && Fishes.second > 6, "without the kit's row, or on an older ship, none; the holes smoke as they did");
	Check(ShimWarned == 0, "nothing the game would warn of");
	std::printf("ship_looks_test %s: %d bad\n", Bad ? "FAILED" : "passed", Bad);
	return Bad ? 1 : 0;
}
