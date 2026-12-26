// The flags on the ships of a fleet action (Battle/SeaFlags, -TheaterSeaFlags=1), held in the cloud: the cloth streams to
// leeward, never stretches, never jumps from frame to frame and hangs in a calm; its triangles show the side its facing
// says; and on every ship the game draws it flies clear of her own upperworks from a place she has. The game's own lines
// that use it are read from its source. Tools/sea_flags/run.sh builds and runs it.
//   Usage: sea_flags_test <Content/Models/Ships> <Source/TheaterCommand> [a file for the preview's cloths]
#include "Battle/LandJson.h"
#include "Battle/SeaFlags.h"
#include "Battle/ShipDecks.h"
#include "Battle/ShipFineCore.h"

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int Checks = 0, Failed = 0;
	void Check(bool bGood, const std::string& What)
	{
		++Checks;
		if (!bGood)
		{
			++Failed;
			std::printf("FAIL %s\n", What.c_str());
		}
	}
	std::string Num(double V)
	{
		char Text[48];
		std::snprintf(Text, sizeof(Text), "%.3f", V);
		return Text;
	}
	constexpr double Pi = 3.14159265358979323846;
	constexpr int Wide = SeaFlags::Along + 1;

	struct Sheet
	{
		float At[SeaFlags::Points * 3], Facing[SeaFlags::Points * 3], Shade[SeaFlags::Points];
		double Far(int A, int B) const
		{
			return std::sqrt(std::pow(At[3 * A] - At[3 * B], 2.0) + std::pow(At[3 * A + 1] - At[3 * B + 1], 2.0) + std::pow(At[3 * A + 2] - At[3 * B + 2], 2.0));
		}
	};

	/** The cloth by itself: Air metres a second toward Way (radians), Frames of a 60th, a fly of Fly. */
	void Weather(double Air, double Way, double Fly, double Torn, uint32_t Seed)
	{
		const std::string Said = "air " + Num(Air) + " toward " + Num(Way) + ", fly " + Num(Fly) + ", torn " + Num(Torn) + ", seed " + std::to_string(Seed) + ": ";
		SeaFlags::Cloth Of;
		Of.Seed = Seed;
		Sheet Was, Is;
		double MostStep = 0.0, MostStretch = 0.0, Lee = 0.0, Down = 0.0, Least = 1.0e9, Wander = 0.0;
		bool bFinite = true, bShade = true;
		int Sides = 0, Wrong = 0;
		const double Hoist = Fly / 1.5;
		constexpr int Frames = 1800;
		for (int F = 0; F < Frames; ++F)
		{
			SeaFlags::Step(Of, Air * std::cos(Way), Air * std::sin(Way), Fly, 1.0 / 60.0);
			SeaFlags::Lay(Of, { 0.0, 0.0, 20.0 }, { 0.0, 0.0, 1.0 }, Hoist, Fly, Torn, Is.At, Is.Facing, Is.Shade);
			for (int K = 0; K < SeaFlags::Points; ++K)
			{
				bFinite = bFinite && std::isfinite(Is.At[3 * K] + Is.At[3 * K + 1] + Is.At[3 * K + 2] + Is.Facing[3 * K] + Is.Facing[3 * K + 1] + Is.Facing[3 * K + 2]);
				bShade = bShade && Is.Shade[K] >= 0.15f && Is.Shade[K] <= 1.0f;
				if (F > 0)
				{
					MostStep = std::max(MostStep, std::sqrt(std::pow(Is.At[3 * K] - Was.At[3 * K], 2.0) + std::pow(Is.At[3 * K + 1] - Was.At[3 * K + 1], 2.0) + std::pow(Is.At[3 * K + 2] - Was.At[3 * K + 2], 2.0)));
				}
			}
			for (int J = 0; J <= SeaFlags::Down; ++J)
			{
				// (along each row the cloth keeps its length: as long as the row, whatever its folds)
				double Long = 0.0;
				float U = 0.0f, V = 0.0f;
				SeaFlags::Picture(Of, Torn, SeaFlags::Along, J, U, V);
				for (int I = 1; I <= SeaFlags::Along; ++I)
				{
					Long += Is.Far(J * Wide + I, J * Wide + I - 1);
				}
				MostStretch = std::max(MostStretch, std::abs(Long / (Fly * U) - 1.0));
			}
			const int End = (SeaFlags::Down / 2) * Wide + SeaFlags::Along;
			const double X = Is.At[3 * End], Y = Is.At[3 * End + 1];
			Lee += (X * std::cos(Way) + Y * std::sin(Way)) / Fly / Frames;
			Down += (20.0 - Hoist * (SeaFlags::Down / 2) / SeaFlags::Down - Is.At[3 * End + 2]) / Fly / Frames;
			Wander = std::max(Wander, std::abs(-X * std::sin(Way) + Y * std::cos(Way)) / Fly);
			for (int K = 0; K < SeaFlags::Points; ++K)
			{
				Least = std::min(Least, static_cast<double>(Is.At[3 * K + 2]));
			}
			if (F % 50 == 0)
			{
				uint32_t Corner[SeaFlags::Corners];
				SeaFlags::Triangles(0, Corner);
				for (int T = 0; T < SeaFlags::Corners; T += 3)
				{
					const float *A = Is.At + 3 * Corner[T], *B = Is.At + 3 * Corner[T + 1], *C = Is.At + 3 * Corner[T + 2];
					const double P[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] }, Q[3] = { C[0] - A[0], C[1] - A[1], C[2] - A[2] };
					// (the engine's front: the corners run round the other way than their cross points)
					const double N[3] = { -(P[1] * Q[2] - P[2] * Q[1]), -(P[2] * Q[0] - P[0] * Q[2]), -(P[0] * Q[1] - P[1] * Q[0]) };
					const double Size = std::sqrt(N[0] * N[0] + N[1] * N[1] + N[2] * N[2]);
					double Dot = 0.0;
					for (int D = 0; D < 3; ++D)
					{
						Dot += N[D] * (Is.Facing[3 * Corner[T] + static_cast<uint32_t>(D)] + Is.Facing[3 * Corner[T + 1] + static_cast<uint32_t>(D)] + Is.Facing[3 * Corner[T + 2] + static_cast<uint32_t>(D)]);
					}
					// (a sliver of a flag that hangs like a rope has hardly a side)
					++Sides;
					Wrong += Size < 0.25 * (Hoist / SeaFlags::Down) * (Fly / SeaFlags::Along) || Dot > 0.0 ? 0 : 1;
				}
			}
			Was = Is;
		}
		Check(bFinite, Said + "every number is one");
		Check(bShade, Said + "its light between 0.15 and 1");
		Check(MostStretch < 1.0e-3, Said + "the cloth keeps its length: " + Num(MostStretch));
		// (at the tattered end of a cloth that hangs folded on itself one in a hundred may not)
		Check(Wrong * 100 <= (Torn > 0.5 && Air < 1.0 ? Sides : 0), Said + "each triangle shows the side its facing says: " + std::to_string(Wrong) + " of " + std::to_string(Sides) + " do not");
		// (the fly's end of a big flag in a gale moves some metres a second: never a jump)
		Check(MostStep * 60.0 < 4.0 + 1.6 * Air, Said + "no jump from frame to frame: at most " + Num(MostStep * 60.0) + " m/s");
		if (Air >= 10.0)
		{
			Check(Lee > 0.55, Said + "it streams to leeward: " + Num(Lee) + " of its fly");
			Check(Down < 0.22, Said + "and stands out: " + Num(Down) + " of its fly down");
			Check(Wander > 0.05 && Wander < 0.75, Said + "its end sweeps across the wind: " + Num(Wander));
		}
		if (Air <= 0.5)
		{
			Check(Down > 0.6, Said + "it hangs in a calm: " + Num(Down));
		}
		Check(Least > 20.0 - Hoist - Fly * 1.01, Said + "nowhere longer than its cloth");
	}

	bool ReadFine(const std::filesystem::path& Path, ShipDecks::Grid& Out)
	{
		std::ifstream In(Path, std::ios::binary);
		const std::vector<uint8_t> File(std::istreambuf_iterator<char>(In), {});
		uint32_t Long = 0;
		const size_t From = ShipFineCore::PackedHead(File.data(), File.size(), Long);
		if (From == 0)
		{
			return false;
		}
		std::vector<uint8_t> Raw(Long, 0);
		uLongf Got = Long;
		ShipFineCore::Mesh Mesh;
		if (uncompress(Raw.data(), &Got, File.data() + From, static_cast<uLong>(File.size() - From)) != Z_OK || !ShipFineCore::Read(Raw.data(), Raw.size(), Mesh))
		{
			return false;
		}
		Out = ShipDecks::Of(Mesh.At.data(), Mesh.At.size() / 3, Mesh.Index.data(), Mesh.Index.size());
		return Out.Good();
	}

	bool ReadOlder(const LandJson::Json& File, ShipDecks::Grid& Out)
	{
		std::vector<float> At;
		std::vector<uint32_t> Index;
		for (const double V : LandJson::Numbers(File["near"]["points"]))
		{
			At.push_back(static_cast<float>(At.size() % 3 == 2 ? V : -V)); // (the file has x forward and y to the right: both turned, as the game turns them)
		}
		for (const double V : LandJson::Numbers(File["near"]["triangles"]))
		{
			Index.push_back(static_cast<uint32_t>(V));
		}
		Out = ShipDecks::Of(At.data(), At.size() / 3, Index.data(), Index.size());
		return Out.Good();
	}

	std::string ClassOf(const std::string& Name)
	{
		auto Is = [&Name](const char* With) { return Name.rfind(With, 0) == 0; };
		return Is("Destroyer") ? "dd" : Is("Cruiser") ? "ca" : Is("Submarine") ? "ss" : Is("Freighter") || Is("Tanker") || Is("Troopship") ? "mv"
			: Is("Carrier") || Is("Akagi") || Is("Kaga") || Is("Soryu") || Is("Hiryu") || Is("Shokaku") || Is("Essex") || Is("Yorktown") ? "cv" : "bb";
	}

	/** One ship: where her flag flies, and how much of it her own upperworks would cut as she steams in every wind she meets. */
	void Hers(const std::string& Name, const ShipDecks::Grid& Decks, const LandJson::Json& File)
	{
		const std::string Class = ClassOf(Name);
		const double Long = Decks.Cols * Decks.Cell;
		SeaFlags::P3 Ensign;
		bool bFound = false;
		for (const LandJson::Json& Socket : File["sockets"].Items)
		{
			if (Socket["name"].Text == "ensign")
			{
				const std::vector<double> At = LandJson::Numbers(Socket["at"]);
				if (At.size() >= 3)
				{
					Ensign = { -At[0], -At[1], At[2] };
					bFound = true;
				}
			}
		}
		Check(bFound, Name + ": her model says where her ensign flies");
		if (!bFound || !SeaFlags::Flies(Class))
		{
			std::printf("  %-18s %s flies none\n", Name.c_str(), Class.c_str());
			return;
		}
		const SeaFlags::Spot Spot = SeaFlags::HoistOf(Class, Long, Ensign, &Decks);
		Check(Spot.Fly >= 3.6 && Spot.Fly <= 7.2 && std::abs(Spot.Fly / Spot.Hoist - 1.5) < 1.0e-9, Name + ": its size " + Num(Spot.Fly) + " by " + Num(Spot.Hoist));
		Check(Class != "dd" || Spot.bMasthead, Name + ": a destroyer's at her masthead");
		Check(Class == "dd" || !Spot.bMasthead, Name + ": the others' where their models have it");
		Check(Class == "mv" || Spot.bMasthead || Spot.bMast, Name + ": a warship's bent on to her mast, not in the air beside it");
		Check(Class == "mv" || Class == "cv" || std::abs(Spot.Head.Y) < 0.3, Name + ": her mast is on her middle line: " + Num(Spot.Head.Y));
		Check(Spot.Head.Z - Spot.Hoist > 3.0, Name + ": its foot well over the sea: " + Num(Spot.Head.Z - Spot.Hoist));
		int In = 0, All = 0;
		// (the air over a ship under way comes from ahead, 40 degrees either way of it for all but the odd one)
		for (int Way = -40; Way <= 40; Way += 10)
		{
			SeaFlags::Cloth Cloth;
			Cloth.Seed = static_cast<uint32_t>(Way + 77);
			for (int F = 0; F < 240; ++F)
			{
				SeaFlags::Step(Cloth, 14.0 * std::cos(Way * Pi / 180.0), 14.0 * std::sin(Way * Pi / 180.0), Spot.Fly, 1.0 / 30.0);
				if (F % 24 != 23)
				{
					continue;
				}
				Sheet Is;
				SeaFlags::Lay(Cloth, Spot.Head, { 0.0, 0.0, 1.0 }, Spot.Hoist, Spot.Fly, 0.05, Is.At, Is.Facing, Is.Shade);
				for (int K = 0; K < SeaFlags::Points; ++K)
				{
					if (K % Wide < 2)
					{
						continue; // (its hoist lies along the mast or the staff)
					}
					++All;
					const int C = static_cast<int>(std::floor((Is.At[3 * K] - Decks.X0) / Decks.Cell)), R = static_cast<int>(std::floor((Is.At[3 * K + 1] - Decks.Y0) / Decks.Cell));
					// (the decks and roofs, without the wires and yards a cloth slides round)
					if (C >= 0 && R >= 0 && C < Decks.Cols && R < Decks.Rows && Decks.Deck[static_cast<size_t>(R) * static_cast<size_t>(Decks.Cols) + static_cast<size_t>(C)] > Is.At[3 * K + 2])
					{
						++In;
					}
				}
			}
		}
		const double Share = 100.0 * In / std::max(All, 1);
		std::printf("  %-18s %s %5.0f m: %3.1f by %3.1f m at %6.1f, %5.1f, %4.1f up%s; %.1f%% of it in her\n", Name.c_str(), Class.c_str(), Long, Spot.Fly, Spot.Hoist, Spot.Head.X, Spot.Head.Y, Spot.Head.Z,
			Spot.bMasthead ? " (masthead)" : Spot.bMast ? (" (on the mast, " + Num(Ensign.X - Spot.Head.X) + " m before the socket)").c_str() : "", Share);
		Check(Share < 6.0, Name + ": clear of her own upperworks, but for " + Num(Share) + "%");
	}

	std::string ReadAll(const std::string& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		std::stringstream Out;
		Out << In.rdbuf();
		return Out.str();
	}
}

int main(int Count, char** Said)
{
	if (Count < 3)
	{
		std::printf("sea_flags_test <Content/Models/Ships> <Source/TheaterCommand> [a file for the preview's cloths]\n");
		return 2;
	}
	std::printf("The cloth\n");
	for (const double Air : { 0.0, 0.5, 2.0, 4.0, 7.0, 10.0, 14.0, 20.0, 30.0 })
	{
		for (const double Fly : { 3.6, 7.2 })
		{
			Weather(Air, 0.7, Fly, 0.05, 11u);
			Weather(Air, -2.9, Fly, 0.55, 4242u);
		}
	}
	{
		// (the wind swings right round, a ship turns under it, the clock stands still, jumps or is no number)
		SeaFlags::Cloth Of;
		Sheet Was, Is;
		double Most = 0.0;
		for (int F = 0; F < 3600; ++F)
		{
			const double Way = F * 2.0 * Pi / 1800.0;
			SeaFlags::Step(Of, 12.0 * std::cos(Way), 12.0 * std::sin(Way), 5.0, F % 700 == 3 ? 0.0 : 1.0 / 60.0);
			SeaFlags::Lay(Of, {}, { 0.0, 0.0, 1.0 }, 3.3, 5.0, 0.1, Is.At, Is.Facing, Is.Shade);
			for (int K = 0; F > 0 && K < SeaFlags::Points; ++K)
			{
				Most = std::max(Most, std::hypot(Is.At[3 * K] - Was.At[3 * K], Is.At[3 * K + 1] - Was.At[3 * K + 1]) * 60.0);
			}
			Was = Is;
		}
		Check(Most < 25.0, "a wind that goes right round: no jump, at most " + Num(Most) + " m/s");
		SeaFlags::Step(Of, std::nan(""), 3.0, 5.0, std::nan(""));
		SeaFlags::Step(Of, 1.0e9, 3.0, 5.0, 1.0e9);
		SeaFlags::Lay(Of, {}, { 0.0, 0.0, 1.0 }, 3.3, 5.0, 0.1, Is.At, Is.Facing, Is.Shade);
		Check(std::isfinite(Is.At[3 * SeaFlags::Points - 1]) && std::abs(Is.At[3 * SeaFlags::Points - 1]) < 20.0, "a wind and a clock that are no numbers: still a flag");
	}
	{
		std::vector<SeaFlags::Cloth> All(36);
		Sheet Is;
		double Sum = 0.0;
		const auto Began = std::chrono::steady_clock::now();
		for (int F = 0; F < 200; ++F)
		{
			for (size_t K = 0; K < All.size(); ++K)
			{
				All[K].Seed = static_cast<uint32_t>(K);
				SeaFlags::Step(All[K], 12.0, 3.0, 5.0, 1.0 / 60.0);
				SeaFlags::Lay(All[K], {}, { 0.0, 0.0, 1.0 }, 3.3, 5.0, 0.1, Is.At, Is.Facing, Is.Shade);
				Sum += Is.At[40];
			}
		}
		const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count() / 200.0;
		Check(std::isfinite(Sum), "a sum");
		std::printf("  a frame's 36 flags: %.3f ms\n", Took);
	}

	std::printf("Which flag\n");
	Check(SeaFlags::FlagOf("GBR", "bb") == "UK.navy" && SeaFlags::FlagOf("UK", "dd") == "UK.navy" && SeaFlags::FlagOf("GBR", "mv") == "UK.trade", "Britain's White and Red Ensigns");
	Check(SeaFlags::FlagOf("JPN", "bb") == "JAP" && SeaFlags::FlagOf("USA", "cv") == "USA" && SeaFlags::FlagOf("CAN", "dd") == "CAN" && SeaFlags::FlagOf("GER", "mv") == "GER", "every other her nation's own, as on the map");
	Check(!SeaFlags::Flies("ss") && SeaFlags::Flies("mv") && SeaFlags::Flies("de"), "a submarine flies none");
	const std::string Source(Said[2]);
	const std::string Flags = ReadAll(Source + "/Campaign/CampaignFlags.cpp"), Stage = ReadAll(Source + "/Battle/AirStage.cpp"), Sea = ReadAll(Source + "/Battle/SeaBattle.cpp"), Ship = ReadAll(Source + "/Release2Ship.cpp"),
		Air = ReadAll(Source + "/Battle/AirBattle.cpp");
	for (const char* Nation : { "USA", "JPN", "GBR", "GER", "ITA", "FRA", "SOV", "CAN", "AUS", "NZL", "SAF", "IND", "NED", "NOR", "DEN", "SWE", "FIN", "POL", "GRE", "TUR", "YUG", "ROM", "BUL", "ESP", "POR", "CHN", "THA", "BRA", "VIC", "FFR" })
	{
		const std::string Flag = SeaFlags::FlagOf(Nation, "dd");
		Check(Flags.find("TEXT(\"" + Flag + "\")") != std::string::npos, std::string(Nation) + ": the game paints her flag, \"" + Flag + "\"");
	}
	Check(Flags.find("Flag == TEXT(\"UK.navy\")") != std::string::npos && Flags.find("Flag == TEXT(\"UK.trade\")") != std::string::npos, "both of Britain's ensigns painted");
	auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
	Check(Has(Stage, "\tif (bFlags)\n\t{\n\t\tShowFlags();\n\t}"), "the stage flies them only when it was told to");
	const size_t Told = Air.find("Stage->SetFlags(true, "), Laid = Air.find("// The ships as the battle lays them (the first view that carries them).");
	Check(Has(Air, "\t\t\tif (!S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirNoShipFlags\")))") && Told != std::string::npos && Told < Laid && Air.find("SetFlags", Told + 20) == std::string::npos,
		"the air battle tells it by day, before its ships are laid, unless a switch says not");
	Check(Has(Air, "WorldVector(AirSky::Wind.X, AirSky::Wind.Y, 0.0).GetSafeNormal();\n\t\t\t\tStage->SetFlags("), "there they blow the way the ships' smoke goes");
	Check(Has(Stage, "SeaWind > 0.0 ? FVector(FMath::Cos(WindYaw) * SeaWind, FMath::Sin(WindYaw) * SeaWind, 0.0) : FVector(FlagBreeze.X, FlagBreeze.Y, 0.0);"), "a sea with a wind of its own keeps that one");
	{
		// (an air battle's ship under way: the water goes past her, so her flag needs her way told. Nose to the wind, across it, before it)
		const double Blows = 6.0, Makes = 13.0;
		for (const double Off : { 0.0, 90.0, 180.0 })
		{
			const double Turn = Off * 3.14159265358979 / 180.0, AirX = -Blows * std::cos(Turn) - Makes, AirY = -Blows * std::sin(Turn);
			SeaFlags::Cloth Hers;
			for (int F = 0; F < 1200; ++F)
			{
				SeaFlags::Step(Hers, AirX, AirY, 5.0, 1.0 / 60.0);
			}
			Check(std::cos(Hers.Yaw) < -0.8 && Hers.Speed > 0.75 * std::hypot(AirX, AirY), "under way with the wind " + std::to_string(static_cast<int>(Off)) + " degrees off her bow her flag streams aft");
		}
	}
	Check(Has(Sea, "bShipFlags = SeaLookSwitches::TakeOnOff(SeaLook, \"TheaterSeaFlags=\");") && Has(Sea, "\tif (bShipFlags)\n\t{\n\t\tStage->SetFlags(true);"), "the fleet action tells it under its own switch");
	Check(Has(Ship, "TEXT(\"-TheaterSeaFlags=1\"), true,") && Has(Ship, "TEXT(\"-TheaterSeaTracers=1\"), true,"), "the flags and the thin tracers on the release 2 list, on");
	Check(Has(Sea, "\tif (bThinTracers)\n\t{\n\t\tEffects->LayOver(TEXT(\"battle-fx-sea-tracers.json\"));"), "the thin tracers laid over the recipe under their own switch");

	std::printf("Every ship\n");
	const std::filesystem::path Models(Said[1]);
	std::vector<std::filesystem::path> Fine, Older;
	for (const auto& Each : std::filesystem::directory_iterator(Models / "Fine"))
	{
		if (Each.path().extension() == ".json")
		{
			Fine.push_back(Each.path());
		}
	}
	for (const auto& Each : std::filesystem::directory_iterator(Models))
	{
		if (Each.path().extension() == ".json" && Each.path().string().find(".sockets.") == std::string::npos)
		{
			Older.push_back(Each.path());
		}
	}
	std::sort(Fine.begin(), Fine.end());
	std::sort(Older.begin(), Older.end());
	Check(Fine.size() >= 33 && Older.size() >= 20, "the ships' files: " + std::to_string(Fine.size()) + " finer, " + std::to_string(Older.size()) + " older");
	for (const std::vector<std::filesystem::path>* List : { &Fine, &Older })
	{
		std::printf(" %s\n", List == &Fine ? "the finer ones" : "the older ones");
		for (const std::filesystem::path& Path : *List)
		{
			std::string Text, Why;
			LandJson::Json File;
			ShipDecks::Grid Decks;
			const bool bRead = LandJson::ReadFile(Path.string(), Text) && LandJson::Parse(Text, File, Why)
				&& (List == &Fine ? ReadFine(Path.parent_path() / (Path.stem().string() + ".mid.shp"), Decks) : ReadOlder(File, Decks));
			Check(bRead, Path.filename().string() + ": read");
			if (bRead)
			{
				Hers(Path.stem().string(), Decks, File);
			}
		}
	}

	if (Count > 3)
	{
		// (for a picture: a cloth's points at some moments, by the air over it)
		std::ofstream Out(Said[3]);
		for (const double Speed : { 1.0, 4.0, 8.0, 14.0, 20.0 })
		{
			SeaFlags::Cloth Of;
			Of.Seed = static_cast<uint32_t>(Speed * 10.0);
			for (int F = 0; F < 600; ++F)
			{
				SeaFlags::Step(Of, Speed, 0.0, 6.0, 1.0 / 60.0);
				if (F >= 300 && F % 20 == 0)
				{
					Sheet Is;
					SeaFlags::Lay(Of, {}, { 0.0, 0.0, 1.0 }, 4.0, 6.0, 0.05, Is.At, Is.Facing, Is.Shade);
					Out << Speed << ' ' << F;
					for (int K = 0; K < SeaFlags::Points; ++K)
					{
						Out << ' ' << Is.At[3 * K] << ' ' << Is.At[3 * K + 1] << ' ' << Is.At[3 * K + 2] << ' ' << Is.Facing[3 * K] << ' ' << Is.Facing[3 * K + 1] << ' ' << Is.Facing[3 * K + 2] << ' ' << Is.Shade[K];
					}
					Out << '\n';
				}
			}
		}
	}
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
