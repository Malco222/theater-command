// Where a ship's decks stand (Battle/ShipDecks), held in the cloud over every ship the game draws: each finer ship's middle
// form as the game reads it (Battle/ShipFineCore) and each older ship's file. For every place a hit's look may burn on her
// (Battle/ShipLooks' places along her) a fire's seat stands on her plating, never in the air over it nor beside her; the
// water of near misses that breaks aboard (Battle/SeaDeluge) has her decks under it; and plain shapes give the numbers
// worked by hand. Tools/ship_decks/run.sh builds and runs it.
//   Usage: ship_decks_test <Content/Models/Ships> [a picture's folder]
#include "Battle/LandJson.h"
#include "Battle/SeaDeluge.h"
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

	struct Model
	{
		std::vector<float> At;
		std::vector<uint32_t> Index;
		void Box(double X0, double X1, double Y0, double Y1, double Z0, double Z1)
		{
			const uint32_t First = static_cast<uint32_t>(At.size() / 3);
			for (int K = 0; K < 8; ++K)
			{
				At.push_back(static_cast<float>(K & 1 ? X1 : X0));
				At.push_back(static_cast<float>(K & 2 ? Y1 : Y0));
				At.push_back(static_cast<float>(K & 4 ? Z1 : Z0));
			}
			for (const uint32_t C : { 0u, 1u, 3u, 0u, 3u, 2u, 4u, 5u, 7u, 4u, 7u, 6u, 0u, 1u, 5u, 0u, 5u, 4u, 2u, 3u, 7u, 2u, 7u, 6u, 0u, 2u, 6u, 0u, 6u, 4u, 1u, 3u, 7u, 1u, 7u, 5u })
			{
				Index.push_back(First + C);
			}
		}
		ShipDecks::Grid Decks() const { return ShipDecks::Of(At.data(), At.size() / 3, Index.data(), Index.size()); }
	};

	bool ReadFine(const std::filesystem::path& Path, Model& Out)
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
		Out.At = Mesh.At;
		Out.Index = Mesh.Index;
		return true;
	}

	/** An older ship's near model, as the game reads it: her bow toward -X, her waterline at 0. */
	bool ReadOlder(const std::filesystem::path& Path, Model& Out)
	{
		std::string Text, Why;
		LandJson::Json File;
		if (!LandJson::ReadFile(Path.string(), Text) || !LandJson::Parse(Text, File, Why))
		{
			return false;
		}
		for (const double V : LandJson::Numbers(File["near"]["points"]))
		{
			Out.At.push_back(static_cast<float>(Out.At.size() % 3 == 2 ? V : -V)); // (the file has x forward and y to the right: both turned, as the game turns them)
		}
		for (const double V : LandJson::Numbers(File["near"]["triangles"]))
		{
			Out.Index.push_back(static_cast<uint32_t>(V));
		}
		return !Out.At.empty() && !Out.Index.empty();
	}

	/** The places along her a look names (ShipLooks.cpp's AlongOf), and how high each was laid before (HeightOf). */
	struct Spot
	{
		const char* Name;
		double Share;
	};
	const Spot Spots[] = { { "bow", -0.44 }, { "turret_fore", -0.31 }, { "fore", -0.27 }, { "bridge", -0.12 }, { "mid", 0.0 }, { "funnel", 0.04 }, { "aft", 0.27 }, { "turret_aft", 0.31 }, { "stern", 0.44 },
		{ "deck -0.36", -0.36 }, { "deck -0.2", -0.2 }, { "deck 0.12", 0.12 }, { "deck 0.2", 0.2 }, { "deck 0.38", 0.38 } };
	double WasHigh(const std::string& At, double High)
	{
		const double Deck = std::min(High * 0.3, 9.0);
		return At == "bridge" ? std::min(High * 0.5, 16.0) : At == "funnel" ? std::min(High * 0.55, 18.0) : At.rfind("turret", 0) == 0 ? Deck + 1.5 : Deck;
	}

	/** How far a disc of Across metres at (X, Y), Z up, hangs over what is under it: the gap a third of it at least has none
	 * greater than (0: a third of it touches her), or -1 where nothing of her is under it at all. */
	double Gap(const ShipDecks::Grid& Of, double X, double Y, double Z, double Across)
	{
		std::vector<double> Gaps;
		const double R = std::clamp(Across * 0.5, 1.0, 12.0);
		for (double DX = -R; DX <= R; DX += Of.Cell)
		{
			for (double DY = -R; DY <= R; DY += Of.Cell)
			{
				const int KX = static_cast<int>(std::floor((X + DX - Of.X0) / Of.Cell)), KY = static_cast<int>(std::floor((Y + DY - Of.Y0) / Of.Cell));
				if (DX * DX + DY * DY <= R * R && KX >= 0 && KY >= 0 && KX < Of.Cols && KY < Of.Rows)
				{
					const float Top = Of.Top[static_cast<size_t>(KY) * static_cast<size_t>(Of.Cols) + static_cast<size_t>(KX)];
					if (Top > ShipDecks::Grid::Nothing)
					{
						Gaps.push_back(std::max(0.0, Z - Top));
					}
				}
			}
		}
		if (Gaps.empty())
		{
			return -1.0;
		}
		std::sort(Gaps.begin(), Gaps.end());
		return Gaps[Gaps.size() / 3];
	}

	/** How much of what stands Across metres wide on her at (X, Y, Z) has no deck of hers within a metre under it: 0 to 1. */
	double Hangs(const ShipDecks::Grid& Of, double X, double Y, double Z, double Across)
	{
		int Under = 0, Whole = 0;
		const double R = 0.5 * Across;
		for (double DX = -R; DX <= R; DX += Of.Cell)
		{
			for (double DY = -R; DY <= R; DY += Of.Cell)
			{
				double Deck = 0.0;
				if (DX * DX + DY * DY <= R * R)
				{
					++Whole;
					Under += ShipDecks::DeckAt(Of, X + DX, Y + DY, Deck) && Deck > Z - 1.0 ? 1 : 0;
				}
			}
		}
		return 1.0 - static_cast<double>(Under) / std::max(Whole, 1);
	}

	/** The falls of water aboard her from near misses all round her, laid as AAirStage::DeckUnder lays them: how many, how
	 * many of them with more than half of their foot in the air, and how many would if laid at the one point under them. */
	struct Water
	{
		int All = 0, Hung = 0, Were = 0;
		bool bNear = true; // (none moved farther than the metre and the four it may)
	};
	Water Aboard(const ShipDecks::Grid& Of, double Long, double Beam)
	{
		Water Out;
		SeaDeluge::Ship Her; // (her bow along the show's +Y, her right hand along its +X: the grid's -X and -Y)
		Her.Long = Long;
		Her.Beam = Beam;
		for (int Shell = 0; Shell < 160; ++Shell)
		{
			const double High = Shell % 3 == 0 ? 20.0 : Shell % 3 == 1 ? 36.0 : 65.0, Hand = Shell % 2 == 0 ? 1.0 : -1.0;
			const double X = Hand * (0.5 * Beam + 0.5 * High * (Shell * 7 % 16) / 16.0), Y = Long * ((Shell * 37 % 160) / 160.0 - 0.5);
			for (const SeaDeluge::Fall& F : SeaDeluge::Over(X, Y, High, Her, static_cast<uint64_t>(Shell) + 1))
			{
				double Deck = 0.0;
				ShipDecks::Place P;
				if (!ShipDecks::DeckAt(Of, -F.Y, -F.X, Deck) || !ShipDecks::Seat(Of, -F.Y, -F.X, F.Across(), 1.0, P))
				{
					continue;
				}
				++Out.All;
				Out.Hung += Hangs(Of, P.X, P.Y, P.Z, F.Across()) > 0.5 ? 1 : 0;
				Out.Were += Hangs(Of, -F.Y, -F.X, Deck, F.Across()) > 0.5 ? 1 : 0;
				Out.bNear = Out.bNear && std::abs(P.X + F.Y) <= 1.01 && std::abs(P.Y + F.X) <= 4.01;
			}
		}
		return Out;
	}

	/** Her side drawn dark with each fire's foot as a dot, red where it was, green where it is: the eye's own check. */
	void Picture(const Model& Of, const std::vector<ShipDecks::Place>& Was, const std::vector<ShipDecks::Place>& Now, const std::string& Path)
	{
		const double Fine = 8.0;
		double X0 = 1e9, X1 = -1e9, Z1 = -1e9;
		for (size_t K = 0; K < Of.At.size(); K += 3)
		{
			X0 = std::min(X0, static_cast<double>(Of.At[K]));
			X1 = std::max(X1, static_cast<double>(Of.At[K]));
			Z1 = std::max(Z1, static_cast<double>(Of.At[K + 2]));
		}
		const int Wide = static_cast<int>((X1 - X0 + 4.0) * Fine), High = static_cast<int>((Z1 + 5.0) * Fine);
		std::vector<uint8_t> Ink(static_cast<size_t>(Wide) * static_cast<size_t>(High) * 3, 235);
		auto Dot = [&](int X, int Y, int R, int G, int B)
		{
			if (X >= 0 && Y >= 0 && X < Wide && Y < High)
			{
				uint8_t* P = &Ink[(static_cast<size_t>(Y) * static_cast<size_t>(Wide) + static_cast<size_t>(X)) * 3];
				P[0] = static_cast<uint8_t>(R);
				P[1] = static_cast<uint8_t>(G);
				P[2] = static_cast<uint8_t>(B);
			}
		};
		std::vector<float> Depth(static_cast<size_t>(Wide) * static_cast<size_t>(High), -1e9f);
		for (size_t K = 0; K + 2 < Of.Index.size(); K += 3)
		{
			double X[3], Y[3], D[3];
			for (size_t C = 0; C < 3; ++C)
			{
				const float* P = &Of.At[static_cast<size_t>(Of.Index[K + C]) * 3];
				X[C] = (P[0] - X0 + 2.0) * Fine;
				Y[C] = High - (P[2] + 3.0) * Fine;
				D[C] = P[1];
			}
			const double Area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
			if (std::abs(Area) < 1e-6) continue;
			for (int R = std::max(0, static_cast<int>(std::min({ Y[0], Y[1], Y[2] }))); R <= std::min(High - 1, static_cast<int>(std::max({ Y[0], Y[1], Y[2] }))); ++R)
			{
				for (int C = std::max(0, static_cast<int>(std::min({ X[0], X[1], X[2] }))); C <= std::min(Wide - 1, static_cast<int>(std::max({ X[0], X[1], X[2] }))); ++C)
				{
					const double PX = C + 0.5, PY = R + 0.5;
					const double W1 = ((PX - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (PY - Y[0])) / Area, W2 = ((X[1] - X[0]) * (PY - Y[0]) - (PX - X[0]) * (Y[1] - Y[0])) / Area;
					if (W1 < 0.0 || W2 < 0.0 || W1 + W2 > 1.0) continue;
					const float Far = static_cast<float>(D[0] + W1 * (D[1] - D[0]) + W2 * (D[2] - D[0]));
					float& Has = Depth[static_cast<size_t>(R) * static_cast<size_t>(Wide) + static_cast<size_t>(C)];
					if (Far > Has)
					{
						Has = Far;
						const int Grey = static_cast<int>(std::clamp(95.0 + Far * 4.0, 40.0, 170.0));
						Dot(C, R, Grey, Grey, Grey + 6);
					}
				}
			}
		}
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			for (const ShipDecks::Place& P : Pass == 0 ? Was : Now)
			{
				const int CX = static_cast<int>((P.X - X0 + 2.0) * Fine), CY = static_cast<int>(High - (P.Z + 3.0) * Fine);
				for (int DY = -28; DY <= 0; ++DY)
				{
					for (int DX = -10; DX <= 10; ++DX)
					{
						if (std::abs(DX) <= 10 + DY / 3)
						{
							Dot(CX + DX, CY + DY, Pass == 0 ? 220 : 250, Pass == 0 ? 40 : 150, Pass == 0 ? 40 : 20);
						}
					}
				}
			}
		}
		std::ofstream Out(Path, std::ios::binary);
		Out << "P6\n" << Wide << " " << High << "\n255\n";
		Out.write(reinterpret_cast<const char*>(Ink.data()), static_cast<std::streamsize>(Ink.size()));
	}
}

int main(int Argc, char** Argv)
{
	if (Argc < 2)
	{
		std::printf("ship_decks_test <Content/Models/Ships> [a picture's folder]\n");
		return 2;
	}
	// A plain ship by hand: a hull 100 m by 10 with her deck 4 m up, a house on it from -20 to -10 with its roof at 9 m, a
	// wire of 10 cm over her whole length at 12 m, and a funnel 3 m square to 14 m.
	{
		Model M;
		M.Box(-50.0, 50.0, -5.0, 5.0, -3.0, 4.0);
		M.Box(-20.0, -10.0, -3.0, 3.0, 4.0, 9.0);
		M.Box(-50.0, 50.0, -0.05, 0.05, 11.9, 12.0);
		M.Box(8.0, 11.0, -1.5, 1.5, 4.0, 14.0);
		M.Box(20.05, 20.45, 3.05, 3.45, 4.0, 6.6);   // (a ventilator)
		M.Box(-50.0, 50.0, 4.9, 4.95, 5.0, 5.05);    // (a rail)
		const ShipDecks::Grid G = M.Decks();
		double Z = 0.0;
		Check(G.Good() && ShipDecks::DeckAt(G, 30.0, 2.0, Z) && std::abs(Z - 4.0) < 1e-3, "by hand: the open deck at 4 m");
		Check(ShipDecks::DeckAt(G, 30.0, 0.0, Z) && std::abs(Z - 4.0) < 1e-3, "by hand: the deck under the wire, not the wire");
		Check(ShipDecks::DeckAt(G, -15.0, 0.0, Z) && std::abs(Z - 9.0) < 1e-3, "by hand: the house's roof at 9 m");
		Check(!ShipDecks::DeckAt(G, 0.0, 8.0, Z) && !ShipDecks::DeckAt(G, 80.0, 0.0, Z), "by hand: no deck beside her or past her end");
		Check(ShipDecks::DeckAt(G, 20.25, 3.25, Z) && std::abs(Z - 4.0) < 1e-3 && ShipDecks::BulkAt(G, 20.25, 3.25, Z) && std::abs(Z - 6.6) < 1e-3, "by hand: a ventilator is no deck, but nobody sees past it");
		Check(ShipDecks::BulkAt(G, 30.0, 4.9, Z) && std::abs(Z - 4.0) < 1e-3 && ShipDecks::BulkAt(G, 30.0, 0.0, Z) && std::abs(Z - 4.0) < 1e-3, "by hand: one sees past a rail and under a wire");
		Check(ShipDecks::BulkAt(G, -15.0, 0.0, Z) && std::abs(Z - 9.0) < 1e-3 && !ShipDecks::BulkAt(G, 0.0, 8.0, Z), "by hand: a house is as high as its roof, and beside her there is nothing");
		ShipDecks::Place P;
		Check(ShipDecks::Seat(G, 0.0, 0.0, 4.0, 4.0, P) && std::abs(P.Z - 4.0) < 1e-3 && std::abs(P.X) < 1e-9 && std::abs(P.Y) < 1e-9, "by hand: a fire amidships where it was asked, on the deck");
		Check(ShipDecks::Seat(G, -15.0, 0.0, 4.0, 4.0, P) && std::abs(P.Z - 9.0) < 1e-3, "by hand: a fire on the house's roof");
		Check(ShipDecks::Seat(G, 50.0, 0.0, 4.0, 5.0, P) && P.X <= 49.0 && std::abs(P.Z - 4.0) < 1e-3, "by hand: a fire asked for on her stern's edge comes inboard");
		Check(!ShipDecks::Seat(G, 200.0, 0.0, 4.0, 5.0, P), "by hand: no seat far off her");
		Check(ShipDecks::Flank(G, 0.0, 2.0, 1.0, P) && std::abs(P.Y - 5.2) < 1e-3 && ShipDecks::Flank(G, 0.0, 2.0, -1.0, P) && std::abs(P.Y + 5.2) < 1e-3, "by hand: her sides 5 m out, a hand's breadth more");
		Check(!ShipDecks::Flank(G, 0.0, 40.0, 1.0, P), "by hand: no side over her masts");
		std::vector<float> Bad = M.At;
		Bad[7] = std::nanf("");
		Check(!ShipDecks::Of(Bad.data(), Bad.size() / 3, M.Index.data(), M.Index.size()).Good() && !ShipDecks::Of(nullptr, 0, nullptr, 0).Good(), "a number that is none, or nothing at all: an empty grid");
		std::vector<uint32_t> Past = M.Index;
		Past[4] = 4000000u;
		Check(ShipDecks::Of(M.At.data(), M.At.size() / 3, Past.data(), Past.size()).Good(), "a corner past the points is passed over");
	}
	// Every ship the game draws.
	const std::filesystem::path Root(Argv[1]);
	std::vector<std::filesystem::path> Files;
	for (const auto& Each : std::filesystem::directory_iterator(Root / "Fine"))
	{
		if (Each.path().string().ends_with(".mid.shp"))
		{
			Files.push_back(Each.path());
		}
	}
	std::sort(Files.begin(), Files.end());
	Check(Files.size() >= 33, "the finer ships are there to read");
	{
		std::vector<std::filesystem::path> Older;
		for (const auto& Each : std::filesystem::directory_iterator(Root))
		{
			const std::string Name = Each.path().filename().string();
			if (Name.ends_with(".json") && Name.find(".sockets.") == std::string::npos)
			{
				Older.push_back(Each.path());
			}
		}
		std::sort(Older.begin(), Older.end());
		Check(Older.size() >= 20, "the older ships are there to read");
		Files.insert(Files.end(), Older.begin(), Older.end());
	}
	double Slowest = 0.0, SlowestSeat = 0.0, WorstWas = 0.0;
	int Hung = 0, Buried = 0, All = 0;
	Water Falls;
	std::string WorstShip;
	for (const std::filesystem::path& File : Files)
	{
		const bool bFine = File.string().ends_with(".shp");
		const std::string Name = File.filename().string().substr(0, File.filename().string().find('.')) + (bFine ? "" : " (older)");
		Model M;
		if (!(bFine ? ReadFine(File, M) : ReadOlder(File, M)))
		{
			Check(false, Name + " does not read");
			continue;
		}
		const auto Began = std::chrono::steady_clock::now();
		const ShipDecks::Grid G = M.Decks();
		Slowest = std::max(Slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Began).count());
		double Least = 1e9, Most = -1e9, Port = 1e9, Star = -1e9, High = 0.0;
		for (size_t K = 0; K < M.At.size(); K += 3)
		{
			Least = std::min(Least, static_cast<double>(M.At[K]));
			Most = std::max(Most, static_cast<double>(M.At[K]));
			Port = std::min(Port, static_cast<double>(M.At[K + 1]));
			Star = std::max(Star, static_cast<double>(M.At[K + 1]));
			High = std::max(High, static_cast<double>(M.At[K + 2]));
		}
		const double Long = Most - Least, Beam = Star - Port;
		std::vector<ShipDecks::Place> WasAt, NowAt;
		std::string Line;
		for (const Spot& S : Spots)
		{
			for (const double Share : { 0.12, 0.3, 0.45 }) // (how wide a fire is, of her beam)
			{
				const double Across = Share * Beam;
				const double Was = WasHigh(S.Name, High), Float = Gap(G, S.Share * Long, 0.0, Was, Across);
				ShipDecks::Place P;
				const auto Asked = std::chrono::steady_clock::now();
				const bool bSeat = ShipDecks::Seat(G, S.Share * Long, 0.0, Across, 0.04 * Long, P);
				SlowestSeat = std::max(SlowestSeat, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Asked).count());
				const double Now = bSeat ? Gap(G, P.X, P.Y, P.Z, Across) : -1.0;
				Check(bSeat && Now >= 0.0 && Now <= 0.35, Name + ", " + S.Name + ": a fire's foot stands on her (" + std::to_string(Now) + " m over what is under it)");
				Check(bSeat && std::abs(P.X - S.Share * Long) <= 0.04 * Long + 1.01 && std::abs(P.Y) <= Beam * 0.5, Name + ", " + S.Name + ": where it was asked, near enough");
				++All;
				Hung += Float > 1.0 ? 1 : 0;
				double Deck = 0.0;
				Buried += ShipDecks::DeckAt(G, S.Share * Long, 0.0, Deck) && Deck - Was > 2.0 ? 1 : 0;
				if (Float > WorstWas)
				{
					WorstWas = Float;
					WorstShip = Name + ", " + S.Name;
				}
				if (Share == 0.3)
				{
					WasAt.push_back({ S.Share * Long, 0.0, Was });
					NowAt.push_back(P);
					char Said[96];
					std::snprintf(Said, sizeof(Said), " %s %.1f>%.1f", S.Name, Was, P.Z);
					Line += S.Share == -0.44 || std::string(S.Name).rfind("deck", 0) != 0 ? Said : "";
				}
			}
		}
		// What else a look has on her: a fire out of her side, steam or a glancing shot at her side (both hands), a burst.
		for (const Spot& S : Spots)
		{
			const double X = S.Share * Long, Reach = 0.04 * Long;
			ShipDecks::Place Deck;
			Check(ShipDecks::For(G, ShipDecks::Look::OnDeck, X, 2.0, Reach, 1.0, Deck) && Gap(G, Deck.X, Deck.Y, Deck.Z, 2.0) <= 0.35, Name + ", " + S.Name + ": a burst on her plating");
			for (const double Hand : { 1.0, -1.0 })
			{
				ShipDecks::Place Side, Out;
				const bool bBoth = ShipDecks::For(G, ShipDecks::Look::AtSide, X, 2.0, Reach, Hand, Side) && ShipDecks::For(G, ShipDecks::Look::SideFire, X, 0.2 * Beam, Reach, Hand, Out);
				Check(bBoth && Side.Y * Hand > 0.0 && std::abs(Side.Y) <= Beam * 0.5 + 0.21 && Side.Z >= 0.99 && Side.Z <= High, Name + ", " + S.Name + ": her side, on the hand it was asked");
				Check(bBoth && std::abs(std::abs(Out.Y) - (std::abs(Side.Y) - 0.7)) < 1e-6 && Out.Z == Side.Z, Name + ", " + S.Name + ": a fire out of her side has its foot in her");
			}
		}
		// The water of a near miss that breaks aboard her (submarines get none that is seen: a deck 5 m wide is all edge).
		if (Beam >= 9.0)
		{
			const Water W = Aboard(G, Long, Beam);
			Check(W.All > 200 && W.bNear && W.Hung * 25 <= W.All, Name + ": water that breaks aboard has her decks under it (" + std::to_string(W.Hung) + " of " + std::to_string(W.All) + " hang)");
			Falls.All += W.All;
			Falls.Hung += W.Hung;
			Falls.Were += W.Were;
		}
		std::printf("%-20s%s\n", Name.c_str(), Line.c_str());
		if (Argc > 2)
		{
			Picture(M, WasAt, NowAt, std::string(Argv[2]) + "/" + Name + ".ppm");
		}
	}
	std::printf("before: of %d fires %d hung more than 1 m over her (the worst %.1f m, %s) and %d lay 2 m or more under her deck; a ship's grid takes %.0f ms at most, a fire's seat %.2f\n", All, Hung, WorstWas, WorstShip.c_str(), Buried, Slowest, SlowestSeat);
	std::printf("water aboard: of %d falls %d hang over half of their foot, %d if laid at the one point under them\n", Falls.All, Falls.Hung, Falls.Were);
	std::printf("%d checks, %d failed\n", Checks, Failed);
	return Failed == 0 ? 0 : 1;
}
