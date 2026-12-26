// Lays every province's name with the game's own BuildWords and ArmySpot (cut.py), beside the airfields and shipyards of
// Campaign/CampaignTrueSeats.cpp and the factories of Campaign/CampaignBigWorks.cpp, and counts what covers a name with
// tc.Map.NamesUnder off and on. Then cuts letters round flags with Campaign/MapLetters.h, and counts from high up which armies'
// flags fly over another province than their own with tc.Map.FlagsHome (Campaign/MapStandard.h) off and on.
//   names_test <places.txt> [-tell]
#include "Campaign/CampaignMapActor.h"
#include "Campaign/BigWorks.h"
#include "Campaign/MapLetters.h"
#include "Campaign/MapStandard.h"

#include <chrono>

namespace
{
	struct FShape
	{
		int32 Id = 0;
		std::vector<std::pair<double, double>> Ring;
	};
	std::vector<FShape> Shapes;
	std::map<std::pair<int, int>, std::vector<size_t>> Squares;
	constexpr double SquareSide = 24.0;
	int32 Checks = 0, Faults = 0;
	void Check(bool bHolds, const std::string& What)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			std::printf("  FAULT: %s\n", What.c_str());
		}
	}

	/** Letters and flags thrown at random: every point of the letter that no flag covers is drawn once, and none that one does. */
	void Letters()
	{
		uint32 Seed = 7;
		auto Roll = [&Seed](double Low, double High) { Seed = Seed * 196314165u + 907633515u; return Low + (High - Low) * static_cast<double>(Seed >> 8) / 16777216.0; };
		using namespace TheaterMapLetters;
		std::vector<FBox> Over, Shown;
		int32 Wrong = 0, Points = 0, Most = 0;
		for (int32 Throw = 0; Throw < 3000; ++Throw)
		{
			const FBox Letter{ 0.0, 0.0, Roll(4.0, 60.0), Roll(6.0, 80.0) };
			Over.clear();
			for (int32 K = Throw % 5; K > 0; --K)
			{
				const double X = Roll(-30.0, 60.0), Y = Roll(-30.0, 80.0);
				Over.push_back({ X, Y, X + Roll(5.0, 50.0), Y + Roll(5.0, 50.0) });
			}
			LeftOf(Letter, Over, 0.0, Shown);
			Most = FMath::Max(Most, static_cast<int32>(Shown.size()));
			for (int32 K = 0; K < 60; ++K)
			{
				const double X = Roll(0.0, Letter.Right), Y = Roll(0.0, Letter.Bottom);
				auto Holds = [X, Y](const FBox& Box) { return X > Box.Left && X < Box.Right && Y > Box.Top && Y < Box.Bottom; };
				const auto Times = std::count_if(Shown.begin(), Shown.end(), Holds);
				Wrong += Times != (std::any_of(Over.begin(), Over.end(), Holds) ? 0 : 1);
				++Points;
			}
		}
		std::printf("letters round flags: %d points of 3000 letters, %d wrong; a letter in %d boxes at most\n", Points, Wrong, Most);
		Check(Wrong == 0, "a letter is drawn over a flag, or twice, or not at all");
		LeftOf({ 0.0, 0.0, 10.0, 10.0 }, { { -1.0, -1.0, 11.0, 11.0 } }, 0.75, Shown);
		Check(Shown.empty(), "a letter wholly behind a flag is drawn");
		LeftOf({ 0.0, 0.0, 10.0, 10.0 }, { { 0.5, -1.0, 11.0, 11.0 } }, 0.75, Shown);
		Check(Shown.empty(), "a sliver is drawn");
	}

	/** Where on the ground an army's flag is seen, that far north and east of the army's place: its standard as ArmyPiece.cpp builds it (in map units), grown and leaning as ShowFor has it from that distance. */
	void FlagSeen(double Distance, bool bHome, double& North, double& East)
	{
		const double U = 1.4, FlagWidth = 6.6 * 0.75 * U, FlagHeight = FlagWidth / 1.5, PlateHeight = std::fmin(FlagHeight * 0.56, 2.7 * U);
		const double Middle = 8.4 * U + FlagHeight * 0.5 - 0.3 * U, Hangs = Middle - FlagHeight * 0.5 - 0.35 * U - PlateHeight;
		const double Growth = std::clamp(Distance / 6000.0, 1.0, 3.0), Rise = std::pow(std::clamp(std::log(Distance / 750.0) / std::log(40.0), 0.0, 1.0), 0.85), LooksDown = 40.0 + 34.0 * Rise;
		const double Step = std::clamp((Distance - 3000.0) / 5500.0, 0.0, 1.0), Lean = std::clamp((LooksDown - 30.0) * 0.85, 0.0, 48.0) * Step * Step * (3.0 - 2.0 * Step);
		const double Up = Middle * Growth - (bHome ? TheaterMapStandard::LetDown(Hangs, Growth) : 0.0), Rad = 3.14159265358979 / 180.0;
		North = 4.1 + Up * std::sin(Lean * Rad) + Up * std::cos(Lean * Rad) / std::tan(LooksDown * Rad);
		East = -3.8 + (0.2 * U + 0.5 * FlagWidth) * Growth;
	}

	void Flags(ACampaignMapActor& Table)
	{
		// (at life size nothing moves, and as the eye rises the flag goes neither under the ground nor up and down again)
		double Last = 0.0;
		bool bSteady = TheaterMapStandard::LetDown(80.0, 1.0) == 0.0;
		for (double Growth = 1.0; Growth <= 3.0; Growth += 0.01)
		{
			const double Down = TheaterMapStandard::LetDown(80.0, Growth), Lowest = 80.0 * Growth - Down;
			bSteady &= Down >= Last && Lowest > 20.0 && Lowest < 80.001;
			Last = Down;
		}
		Check(bSteady, "a standard is let down by fits and starts, or into the ground");
		for (const double Distance : { 9000.0, 14000.0, 20000.0 })
		{
			int32 Abroad[2] = {}, OverOthers[2] = {}, Missed = 0;
			double Off[2] = {};
			for (int32 Way = 0; Way < 2; ++Way)
			{
				double North = 0.0, East = 0.0;
				FlagSeen(Distance, Way > 0, North, East);
				ACampaignMapActor::bFlagsHome = Way > 0;
				Off[Way] = North;
				for (const FCampaignRegion& Region : Table.Data.Regions)
				{
					const FVector2D Army = Table.WorldToMap(Table.ArmySpot(Region.Id, 0, 1));
					const int32 Over = Table.Data.FindRegionAt(Army.X + East, Army.Y - North);
					Abroad[Way] += Over != Region.Id && Over != INDEX_NONE;
					OverOthers[Way] += Over != INDEX_NONE && Table.Data.Regions[Over].Home != Region.Home;
					Missed += Table.Data.FindRegionAt(Army.X, Army.Y) != Region.Id;
				}
			}
			std::printf("flags from %.0f away: %.0f units north of their army before, %.0f now; %d fly over another province before, %d now; over another country %d, now %d\n", Distance, Off[0], Off[1], Abroad[0], Abroad[1], OverOthers[0], OverOthers[1]);
			Check(Abroad[1] * 4 < Abroad[0] * 3, "nearly as many flags as before fly over another province");
			Check(OverOthers[1] * 3 < OverOthers[0], "more than one flag in three of those that flew over another country still does");
			Check(Missed <= 2, "an army stands outside its own province"); // (as many as before, for its two ways)
		}
	}
}

int32 FCampaignMapData::FindRegionAt(double X, double Y) const
{
	const auto Found = Squares.find({ static_cast<int>(std::floor(X / SquareSide)), static_cast<int>(std::floor(Y / SquareSide)) });
	if (Found == Squares.end())
	{
		return INDEX_NONE;
	}
	for (const size_t Which : Found->second)
	{
		bool bIn = false;
		const auto& Ring = Shapes[Which].Ring;
		for (size_t I = 0, J = Ring.size() - 1; I < Ring.size(); J = I++)
		{
			if ((Ring[I].second > Y) != (Ring[J].second > Y) && X < (Ring[J].first - Ring[I].first) * (Y - Ring[I].second) / (Ring[J].second - Ring[I].second) + Ring[I].first)
			{
				bIn = !bIn;
			}
		}
		if (bIn)
		{
			return Shapes[Which].Id;
		}
	}
	return INDEX_NONE;
}

/** The army pieces' own switch (tc.Map.TrueArmies): on where TRUE_ARMIES is set. */
struct AArmyPiece
{
	static bool InTheField() { static const bool bOn = std::getenv("TRUE_ARMIES") != nullptr; return bOn; }
};

#include "map_names.inc"

int main(int Count, char** Words)
{
	std::FILE* In = Count > 1 ? std::fopen(Words[1], "r") : nullptr;
	if (!In)
	{
		return 2;
	}
	const bool bTell = Count > 2;
	ACampaignMapActor Table;
	static char Line[1 << 20];
	int32 First = -1; // (the whole world's map goes on from Europe's: its provinces are counted from its own first)
	while (std::fgets(Line, sizeof Line, In))
	{
		char* At = Line + 1;
		auto Next = [&At]() { return std::strtod(At, &At); };
		if (Line[0] == 'T')
		{
			FCampaignRegion Region;
			Region.Id = static_cast<int32>(Next());
			First = First < 0 ? Region.Id : First;
			Region.Id -= First;
			Region.Factories = static_cast<int32>(Next());
			Region.VictoryPoints = static_cast<int32>(Next());
			Region.bPort = Next() > 0.0;
			Region.bOil = Next() > 0.0;
			Region.bCapital = Next() > 0.0;
			Region.Terrain = Next() > 0.0 ? "urban" : "plains";
			Region.Center.X = Next();
			Region.Center.Y = Next();
			Region.Centroid.X = Next();
			Region.Centroid.Y = Next();
			Table.RoofsOf[Region.Id] = Next();
			for (int32 K = static_cast<int32>(Next()); K > 0; --K)
			{
				const int32 Beside = static_cast<int32>(Next()) - First;
				if (Beside >= 0)
				{
					Region.Neighbors.Add(Beside);
				}
			}
			Region.Home = std::string(At + 1, std::strcspn(At + 1, " "));
			At += 1 + Region.Home.size();
			Region.Name = std::string(At + 1, std::strcspn(At + 1, "\n"));
			Region.Owner = "ANY";
			Table.Data.Regions.Add(Region);
		}
		else if (Line[0] == 'R')
		{
			FShape Shape;
			Shape.Id = static_cast<int32>(Next()) - First;
			double Low[2] = { 1e9, 1e9 }, High[2] = { -1e9, -1e9 };
			for (char* End = nullptr;; )
			{
				const double X = std::strtod(At, &End);
				if (End == At)
				{
					break;
				}
				At = End;
				const double Y = Next();
				Shape.Ring.emplace_back(X, Y);
				Low[0] = std::fmin(Low[0], X); Low[1] = std::fmin(Low[1], Y);
				High[0] = std::fmax(High[0], X); High[1] = std::fmax(High[1], Y);
			}
			for (int I = static_cast<int>(std::floor(Low[0] / SquareSide)); I <= static_cast<int>(std::floor(High[0] / SquareSide)); ++I)
			{
				for (int J = static_cast<int>(std::floor(Low[1] / SquareSide)); J <= static_cast<int>(std::floor(High[1] / SquareSide)); ++J)
				{
					Squares[{ I, J }].push_back(Shapes.size());
				}
			}
			Shapes.push_back(Shape);
		}
	}
	std::fclose(In);
	const int32 Everywhere = Table.Data.Regions.Num();
	for (FCampaignRegion& Region : Table.Data.Regions)
	{
		for (int32 K = Region.Neighbors.Num() - 1; K >= 0; --K)
		{
			if (Region.Neighbors[K] >= Everywhere)
			{
				Region.Neighbors.erase(Region.Neighbors.begin() + K);
			}
		}
	}
	Table.GroundGiven = [](double X, double Y) { FCampaignMapData None; return None.FindRegionAt(X, Y) < 0 ? -0.5 : 1.3; };
	Table.Data.Nations["ANY"].Color = FColor::FromHex("8C2F39");
	TArray<FIntVector4> Works;
	Works.SetNum(Everywhere);
	for (int32 Id = 0; Id < Everywhere; ++Id)
	{
		Works[Id].W = 1 + Id % 4;
		Works[Id].Y = Table.Data.Regions[Id].bPort ? 1 + Id % 3 : 0;
	}
	Table.TendBigWorks();
	Table.SeatWorks(Works);
	Table.LastWorks = Works;
	Table.StandSeats(Works, true);
	// ---- The names, as they lay and as they lie now.
	int32 Under[2] = {}, OnWork[2] = {}, Crossed[2] = {}, Roofed[2] = {}, Afloat[2] = {}, Names[2] = {};
	TArray<ACampaignMapActor::FMapWord> Was;
	for (int32 Way = 0; Way < 2; ++Way)
	{
		ACampaignMapActor::bNamesUnder = Way > 0;
		const auto Began = std::chrono::steady_clock::now();
		Table.BuildWords();
		const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count();
		std::map<std::string, int32> IdOf;
		for (const FCampaignRegion& Region : Table.Data.Regions) { IdOf[Region.Name] = Region.Id; }
		Names[Way] = Table.MapWords.Num();
		for (int32 K = 0; K < Table.MapWords.Num(); ++K)
		{
			const auto& Word = Table.MapWords[K];
			const int32 Id = IdOf[Word.Text];
			const double HalfWide = 0.55 * Word.Height * static_cast<double>(Word.Text.size());
			auto Hides = [&](int32 Other)
			{
				const FVector2D Army = Table.WorldToMap(Table.ArmySpot(Other, 0, 1));
				return TheaterBigWorks::HidesWord(Word.From.X - Army.X, Word.From.Y - Army.Y, 5.8, 5.8, HalfWide, Word.Height, 0.0);
			};
			const bool bUnder = Hides(Id) || Table.Data.Regions[Id].Neighbors.ContainsByPredicate(Hides);
			Under[Way] += bUnder;
			OnWork[Way] += Table.SeatHidesWord(Id, Word.From, HalfWide, Word.Height);
			Roofed[Way] += Word.bOverRoofs;
			Afloat[Way] += Table.Data.FindRegionAt(Word.From.X, Word.From.Y) != Id;
			for (int32 J = 0; J < K; ++J)
			{
				const auto& Other = Table.MapWords[J];
				Crossed[Way] += std::fabs(Other.From.Y - Word.From.Y) < 0.5 * (Word.Height + Other.Height) && std::fabs(Other.From.X - Word.From.X) < HalfWide + 0.55 * Other.Height * static_cast<double>(Other.Text.size());
			}
			if (bTell && Way > 0 && bUnder)
			{
				std::printf("  still under an army: %s\n", Word.Text.c_str());
			}
		}
		std::printf("%s: %d names in %.0f ms: %d under an army's place, %d on an airfield or a shipyard, %d across another; %d over roofs, %d off their own land\n", Way ? "now" : "before", Names[Way], Took, Under[Way], OnWork[Way], Crossed[Way], Roofed[Way], Afloat[Way]);
	}
	Check(Names[0] == Names[1] && Names[1] > Everywhere / 3, "a name is lost");
	Check(Under[1] * 5 < Under[0], "an army still covers more than one name in five of those it did");
	const int32 Allowed = AArmyPiece::InTheField() ? 1 : 0; // (beside armies in the field, one name of the whole world's 1692 touches another)
	Check(OnWork[1] <= OnWork[0] && Crossed[1] <= Crossed[0] + Allowed && Roofed[1] <= Roofed[0] && Afloat[1] <= Afloat[0], "more names than before lie on a work, another name, the roofs or a neighbour's land");
	Letters();
	Flags(Table);
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
