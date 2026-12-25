// The test of the sea's light on the ships (the row "shipsealight": Battle/ShipSeaInk.inl, Battle/ShipSeaCore.h): the web of
// light by itself, then every finer ship's own points through the ink. No Unreal and no graphics chip; the ink is the shader's
// own text compiled as C++.
//
//   sea_test <Source/TheaterCommand> <Content/Models/Ships/Fine>
#include "../ship_grit/chip.h"
#include "../ship_grit/ship_file.h"

#include "Battle/ShipSeaCore.h"

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>

using Chip::float3;
using ShipGritCore::Kind;

namespace
{
	int Passed = 0, Failed = 0;
	void Check(bool bGood, const std::string& What, const std::string& Said = std::string())
	{
		(bGood ? Passed : Failed) += 1;
		if (!bGood)
		{
			std::printf("  FAILED: %s%s%s\n", What.c_str(), Said.empty() ? "" : ": ", Said.c_str());
		}
	}
	std::string Num(double X) { return std::to_string(X); }
	bool Within(double X, double Least, double Most) { return std::isfinite(X) && X >= Least && X <= Most; }
}

int main(int Count, char** Said)
{
	if (Count < 3)
	{
		std::fprintf(stderr, "sea_test <Source/TheaterCommand> <Fine>\n");
		return 2;
	}
	const std::string Source = Said[1], Fine = Said[2];
	Chip::ShipSeaFns Ink;

	std::printf("The web of light\n");
	{
		// (its mean is what the light off the water comes to: with the web finer or coarser it must neither grow nor fade)
		double Least = 10.0, Most = 0.0, Peak = 0.0, Low = 10.0;
		for (const float Way : { 0.5f, 1.5f, 4.0f, 9.0f, 20.0f, 45.0f })
		{
			for (const float Foot : { 0.01f, 0.05f, 0.12f, 0.25f })
			{
				double Sum = 0.0;
				const int Places = 6000;
				for (int K = 0; K < Places; ++K)
				{
					const float X = std::fmod(0.7548777f * static_cast<float>(K), 1.0f) * 180.0f, Y = std::fmod(0.5698403f * static_cast<float>(K), 1.0f) * 60.0f, Now = static_cast<float>(K % 40) * 3.7f;
					const double Web = Ink.Web(X, Y, Way, Now, Foot);
					Sum += Web;
					Peak = std::max(Peak, Web);
					Low = std::min(Low, Web);
				}
				Least = std::min(Least, Sum / Places);
				Most = std::max(Most, Sum / Places);
			}
		}
		std::printf("  means %.2f to %.2f, points %.2f to %.2f\n", Least, Most, Low, Peak);
		Check(Within(Least, 0.80, 1.20) && Within(Most, 0.80, 1.25), "its mean stays about 1, near and far", Num(Least) + " to " + Num(Most));
		Check(Within(Low, 0.0, 1.0) && Within(Peak, 1.0, 4.4), "no point of it burns out", Num(Low) + " to " + Num(Peak));
		// (it wanders and does not jump: a sixtieth of a second on, a point has hardly changed; two seconds on, it has)
		double Step = 0.0, Later = 0.0;
		for (int K = 0; K < 4000; ++K)
		{
			const float X = 0.31f * static_cast<float>(K % 97), Y = 0.17f * static_cast<float>(K % 61), Now = 0.9f * static_cast<float>(K % 53);
			const float Here = Ink.Web(X, Y, 4.0f, Now, 0.02f);
			Step = std::max(Step, static_cast<double>(std::fabs(Ink.Web(X, Y, 4.0f, Now + 1.0f / 60.0f, 0.02f) - Here)));
			Later += std::fabs(Ink.Web(X, Y, 4.0f, Now + 2.0f, 0.02f) - Here) / 4000.0;
		}
		std::printf("  a sixtieth of a second moves a point by %.2f at the most, two seconds by %.2f on the whole\n", Step, Later);
		Check(Step < 0.60 && Later > 0.15, "it wanders and does not jump", Num(Step) + ", " + Num(Later));
		Check(Ink.Near(0.30f) == 0.0f && Ink.Near(1.0f) == 0.0f && Ink.Near(0.05f) == 1.0f, "gone by the size at which her middle form takes over");
	}

	std::printf("How much of it\n");
	{
		double Before = 1.0;
		bool bFalls = true, bBounds = true, bAir = true;
		for (int Degrees = 3; Degrees <= 90; Degrees += 3)
		{
			const double Up = std::sin(static_cast<double>(Degrees) / 57.2957795), Share = ShipSeaCore::ThrownShare(Up);
			bFalls = bFalls && Share <= Before;
			bBounds = bBounds && Within(Share, 0.019, 0.30);
			Before = Share;
			const double R = ShipSeaCore::AirLeaves(0, Up), G = ShipSeaCore::AirLeaves(1, Up), B = ShipSeaCore::AirLeaves(2, Up);
			bAir = bAir && Within(R, 0.0, 1.0) && R > G && G > B && B > 0.0;
		}
		Check(bFalls && bBounds, "a low sun skips off the water and a high one goes into it");
		Check(bAir, "and the air takes blue before red");
		// (the figures of Battle/AIR-SCENE.md: at 13 degrees 1.45 red over green and 0.6 blue over green)
		const double Low = std::sin(13.0 / 57.2957795), Green = ShipSeaCore::AirLeaves(1, Low);
		Check(Within(ShipSeaCore::AirLeaves(0, Low) / Green, 1.35, 1.55) && Within(ShipSeaCore::AirLeaves(2, Low) / Green, 0.54, 0.66), "as much as was measured at Bremen");
		const double Key[3] = { 7.0, 7.0, 7.0 };
		const ShipSeaCore::Four Down = ShipSeaCore::LightOf(Key, -0.1, "Iowa"), DownGlow = ShipSeaCore::GlowOf(Key, -0.1, 30.0);
		Check(Down.X == 0.0f && Down.Y == 0.0f && Down.Z == 0.0f && DownGlow.X == 0.0f && DownGlow.Z == 0.0f, "none from a sun that is down");
		Check(Down.W == ShipSeaCore::DeckOf("Iowa") && DownGlow.W == 15.0f && ShipSeaCore::DeckOf("NoSuchShip") > 1.0f, "her deck's height and half her beam go with it");
	}

	std::printf("The table\n");
	std::set<std::string> Models, Rows;
	for (const auto& Each : std::filesystem::directory_iterator(Fine))
	{
		if (Each.path().extension() == ".json") Models.insert(Each.path().stem().string());
	}
	for (const ShipSeaCore::Side& Each : ShipSeaCore::Table)
	{
		Check(Rows.insert(Each.Name).second && Models.count(Each.Name) == 1, "each ship once, and each has a model", Each.Name);
	}
	for (const std::string& Each : Models)
	{
		Check(Rows.count(Each) == 1, "each finer model has its row (Tools/ship_plate/fit.cpp prints a new one's \"side\")", Each);
		// (and it is her own: the upper edge of her hull's paint over the middle of her length, as fit.cpp takes it)
		ShipFile Ship;
		if (!Ship.Read(Fine, Each, ShipFineCore::Form::Mid)) continue;
		const double Half = 0.5 * (Ship.Mesh.Most[0] - Ship.Mesh.Least[0]);
		std::map<int, double> Tall;
		for (uint32_t K = 0; K < Ship.Mesh.Points; ++K)
		{
			const int Tenth = static_cast<int>(std::floor(-Ship.Mesh.At[K * 3] / Half * 10.0));
			if (Ship.KindAt(K) != Kind::Hull || std::abs(static_cast<int>(Ship.Mesh.Facing[K * 3 + 2])) >= 60 || Tenth < -4 || Tenth >= 4) continue;
			double& Top = Tall[Tenth];
			Top = std::max(Top, static_cast<double>(Ship.Mesh.At[K * 3 + 2]));
		}
		std::vector<double> Middle;
		for (const auto& One : Tall) Middle.push_back(One.second);
		std::sort(Middle.begin(), Middle.end());
		Check(!Middle.empty() && std::fabs(Middle[Middle.size() / 2] - ShipSeaCore::DeckOf(Each)) < 0.25, "her deck stands where the table says", Middle.empty() ? Each : Each + " " + Num(Middle[Middle.size() / 2]));
	}

	std::printf("Her own points\n");
	const float3 Suns[3] = { float3(0.35f, 0.81f, 0.47f), float3(-0.80f, -0.55f, 0.24f), float3(0.10f, -0.45f, 0.89f) };
	long Asked = 0;
	double Wettest = 0.0, Hottest = 0.0;
	for (const std::string& Name : Models)
	{
		ShipFile Ship;
		if (!Ship.Read(Fine, Name, ShipFineCore::Form::Far))
		{
			Check(false, "she reads", Name);
			continue;
		}
		const float Half = 0.5f * (Ship.Mesh.Most[0] - Ship.Mesh.Least[0]), HalfBeam = 0.5f * (Ship.Mesh.Most[1] - Ship.Mesh.Least[1]), Deck = ShipSeaCore::DeckOf(Name);
		bool bDark = true, bUnder = true, bDry = true, bLow = true, bWhole = true, bSoaked = true;
		double Lit[2] = { 0.0, 0.0 };
		long Sides[2] = { 0, 0 };
		for (size_t K = 0; K + 2 < Ship.Mesh.Index.size(); K += 3)
		{
			const uint32_t I[3] = { Ship.Mesh.Index[K], Ship.Mesh.Index[K + 1], Ship.Mesh.Index[K + 2] };
			auto P = [&Ship](uint32_t At) { return float3(-Ship.Mesh.At[At * 3], -Ship.Mesh.At[At * 3 + 1], Ship.Mesh.At[At * 3 + 2]); };
			const float3 A = P(I[0]), B = P(I[1]), C = P(I[2]), U = B - A, V = C - A;
			float3 N(U.y * V.z - U.z * V.y, U.z * V.x - U.x * V.z, U.x * V.y - U.y * V.x);
			const float Twice = std::sqrt(N.x * N.x + N.y * N.y + N.z * N.z);
			if (Twice < 1e-6f) continue;
			N = N * (1.0f / Twice);
			const Kind What = Ship.KindAt(I[0]);
			const float Of = static_cast<float>(What);
			const bool bSide = What == Kind::Hull || What == Kind::Boot || What == Kind::Antifoul;
			const int Places = std::clamp(static_cast<int>(Twice * 0.2f), 1, 12);
			for (int S = 0; S < Places; ++S)
			{
				float X = std::fmod(0.5f + 0.7548777f * static_cast<float>(S + 1), 1.0f), Y = std::fmod(0.5f + 0.5698403f * static_cast<float>(S + 1), 1.0f);
				if (X + Y > 1.0f) { X = 1.0f - X; Y = 1.0f - Y; }
				const float3 At = A + U * X + V * Y;
				const float Now = static_cast<float>(Asked % 60);
				++Asked;
				for (const float3& Sun : Suns)
				{
					const float Thrown = Ink.Thrown(At, N, Sun, Of, HalfBeam, Deck, Now, 0.04f), Toward = N.x * Sun.x + N.y * Sun.y - N.z * Sun.z;
					bWhole = bWhole && Within(Thrown, 0.0, 5.0);
					bDark = bDark && (Toward > 0.0f || Thrown == 0.0f);
					bUnder = bUnder && (At.z >= -0.4f || Thrown == 0.0f);
					Hottest = std::max(Hottest, static_cast<double>(Thrown));
				}
				const float Glows = Ink.Glows(At, N, Of, HalfBeam, Deck);
				bWhole = bWhole && Within(Glows, 0.0, 1.0);
				bUnder = bUnder && (At.z >= -0.4f || Glows == 0.0f);
				const float Wet = Ink.Wet(At, Of, Half, Now, 0.04f);
				bWhole = bWhole && Within(Wet, 0.0, 1.0);
				bDry = bDry && (bSide || Wet == 0.0f);
				bLow = bLow && (!bSide || At.z > -0.2f || Wet == 1.0f) && (At.z < 6.0f || Wet == 0.0f);
				Wettest = std::max(Wettest, Wet > 0.5f ? static_cast<double>(At.z) : 0.0);
				float3 Left;
				const float3 Paint = Ink.Soaked(float3(0.21f, 0.23f, 0.25f), Wet, float3(0.52f, 0.42f, 0.0f), Left);
				bSoaked = bSoaked && Within(Paint.y / 0.23, 0.6599, 1.0001) && Within(Left.x, 0.189, 0.5201) && Within(Left.y, 0.4199, 0.5001);
				if (What == Kind::Hull && std::fabs(N.z) < 0.4f && std::fabs(N.y) > 0.8f && At.z > 0.5f)
				{
					// (her two sides, the sun on her right hand: the light off the water is on that side of her alone)
					const int Which = N.y > 0.0f ? 1 : 0;
					Lit[Which] += Ink.Thrown(At, N, Suns[0], Of, HalfBeam, Deck, Now, 0.04f);
					++Sides[Which];
				}
			}
		}
		Check(bWhole, "nothing goes out of bounds", Name);
		Check(bDark, "nothing is thrown on what looks away from the sun on the water", Name);
		Check(bUnder, "none of it lies under the water", Name);
		Check(bDry, "only her hull is wet, never her decks or her upper works", Name);
		Check(bLow, "she is wet at the water and dry six metres over it", Name);
		Check(bSoaked, "wet paint is darker and glossier, by no more than water makes it", Name);
		if (Sides[0] > 40 && Sides[1] > 40)
		{
			const double Light = Lit[1] / static_cast<double>(Sides[1]), Dark = Lit[0] / static_cast<double>(Sides[0]);
			Check(Light > 0.25 && Light < 1.2 && Dark < 0.05, "it lies on her sunlit side", Name + ", " + Num(Light) + " against " + Num(Dark));
		}
	}
	std::printf("  %ld places on %zu ships; wet up to %.1f m, the brightest point %.1f times the mean\n", Asked, Models.size(), Wettest, Hottest);
	Check(Models.size() >= 44 && Asked > 100000, "all of them asked", Num(static_cast<double>(Asked)));

	std::printf("Her corners' shade\n");
	{
		// A plate six metres square with a porthole's rim of eight points in its middle, and beside it a wall whose foot is dark.
		auto Made = [](std::vector<std::pair<float3, int>> Points, std::vector<uint32_t> Index)
		{
			ShipFineCore::Mesh Of;
			for (const std::pair<float3, int>& P : Points)
			{
				Of.At.insert(Of.At.end(), { P.first.x, P.first.y, P.first.z });
				Of.Facing.insert(Of.Facing.end(), { int8_t(0), int8_t(127), int8_t(0) });
				Of.Shade.push_back(static_cast<uint8_t>(P.second));
			}
			Of.Points = static_cast<uint32_t>(Points.size());
			Of.Index = std::move(Index);
			Of.Triangles = static_cast<uint32_t>(Of.Index.size() / 3);
			return Of;
		};
		std::vector<std::pair<float3, int>> Points = { { float3(-3, 0, -3), 240 }, { float3(3, 0, -3), 240 }, { float3(3, 0, 3), 240 }, { float3(-3, 0, 3), 240 } };
		std::vector<uint32_t> Index;
		for (uint32_t K = 0; K < 8; ++K)
		{
			const double Turn = 0.785398 * K + 0.392699;
			Points.push_back({ float3(static_cast<float>(0.2 * std::cos(Turn)), 0.0f, static_cast<float>(0.2 * std::sin(Turn))), 120 });
			// (each rim point to the next one and to the corner on their side of the plate, and that corner to the next)
			const uint32_t Corner = Turn < 1.5708 ? 2 : Turn < 3.1416 ? 3 : Turn < 4.7124 ? 0 : 1, After = Corner == 3 ? 0 : Corner + 1;
			Index.insert(Index.end(), { 4 + K, 4 + (K + 1) % 8, K % 2 == 0 ? Corner : After });
			if (K % 2 == 1) { Index.insert(Index.end(), { 4 + K, Corner, After }); }
		}
		ShipFineCore::Mesh Plate = Made(Points, Index);
		const uint32_t Lifted = ShipFineCore::EvenShade(Plate);
		int Rim = 255;
		for (size_t K = 4; K < 12; ++K) { Rim = std::min(Rim, static_cast<int>(Plate.Shade[K])); }
		Check(Lifted == 8 && Rim >= 220 && Rim < 240 && Plate.Shade[0] == 240, "a porthole in a bare plate keeps a breath of its dark, no star of it", std::to_string(Lifted) + ", " + std::to_string(Rim));
		ShipFineCore::Mesh Wall = Made({ { float3(0, 0, 0), 130 }, { float3(3, 0, 0), 130 }, { float3(6, 0, 0), 130 }, { float3(0, 0, 2.4f), 250 }, { float3(3, 0, 2.4f), 250 }, { float3(6, 0, 2.4f), 250 } }, { 0, 1, 4, 0, 4, 3, 1, 2, 5, 1, 5, 4 });
		Check(ShipFineCore::EvenShade(Wall) == 0 && Wall.Shade[1] == 130, "a wall's dark foot stays dark");
		ShipFineCore::Mesh Bare = Made(Points, Index), None;
		Bare.Shade.clear();
		Check(ShipFineCore::EvenShade(Bare) == 0 && Bare.Shade.empty() && ShipFineCore::EvenShade(None) == 0, "a mesh without shade, or without anything, is left alone");
		// Every ship: triangles over a metre long with one corner much darker than both the others are the smudges.
		auto Smudges = [](const ShipFineCore::Mesh& Of)
		{
			long Many = 0;
			for (size_t T = 0; T + 2 < Of.Index.size(); T += 3)
			{
				int Shade[3];
				double Long = 0.0;
				for (size_t C = 0; C < 3; ++C)
				{
					const size_t A = Of.Index[T + C], B = Of.Index[T + (C + 1) % 3];
					Shade[C] = Of.Shade[A];
					Long = std::max(Long, std::hypot(static_cast<double>(Of.At[A * 3] - Of.At[B * 3]), static_cast<double>(Of.At[A * 3 + 1] - Of.At[B * 3 + 1]), static_cast<double>(Of.At[A * 3 + 2] - Of.At[B * 3 + 2])));
				}
				std::sort(Shade, Shade + 3);
				Many += Long > 1.0 && Shade[1] - Shade[0] > 38 ? 1 : 0;
			}
			return Many;
		};
		long Before = 0, After = 0, Points2 = 0, Raised = 0;
		for (const std::string& Name : Models)
		{
			ShipFile File;
			if (!File.Read(Fine, Name, ShipFineCore::Form::Near)) { Check(false, "her near form reads", Name); continue; }
			ShipFineCore::Mesh Even = File.Mesh;
			const uint32_t Many = ShipFineCore::EvenShade(Even);
			uint32_t Other = 0;
			bool bNeverDarker = Even.Shade.size() == File.Mesh.Shade.size();
			for (size_t K = 0; bNeverDarker && K < Even.Shade.size(); ++K)
			{
				bNeverDarker = Even.Shade[K] >= File.Mesh.Shade[K];
				Other += Even.Shade[K] != File.Mesh.Shade[K] ? 1 : 0;
			}
			const long Was = Smudges(File.Mesh), Is = Smudges(Even);
			Check(bNeverDarker && Other <= Many && Many > 0 && Many < Even.Points / 15, "a few of her points lifted, none made darker", Name + ", " + std::to_string(Many) + " of " + std::to_string(Even.Points));
			Check(Even.At == File.Mesh.At && Even.Facing == File.Mesh.Facing && Even.Index == File.Mesh.Index && Even.Paint == File.Mesh.Paint && Even.Wear == File.Mesh.Wear && Even.Soot == File.Mesh.Soot && Even.Salt == File.Mesh.Salt, "and nothing of her but the shade", Name);
			Check(Is < Was, "fewer smudges on her", Name + ", " + std::to_string(Was) + " to " + std::to_string(Is));
			Before += Was; After += Is; Points2 += Even.Points; Raised += Many;
		}
		std::printf("  %ld of %ld points lifted; long triangles with one dark corner: %ld, now %ld\n", Raised, Points2, Before, After);
		Check(After * 100 < Before * 80, "a fifth of the smudges and more are gone", std::to_string(Before) + " to " + std::to_string(After));
	}

	std::printf("The game's own lines\n");
	{
		auto Text = [&Source](const char* File) { return ShipFile::Text(Source + File); };
		const std::string Sea = Text("/Battle/SeaBattle.cpp"), Air = Text("/Battle/AirBattle.cpp"), Stage = Text("/Battle/AirStage.cpp"), Head = Text("/Battle/AirStage.h"), Switches = Text("/Battle/SeaLookSwitches.h"), List = Text("/Release2Ship.cpp");
		auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
		auto Before = [](const std::string& In, const char* First, const char* Then)
		{
			const size_t A = In.find(First), B = In.find(Then);
			return A != std::string::npos && B != std::string::npos && A < B && In.find(First, A + 1) == std::string::npos;
		};
		Check(Has(Sea, "bShipSeaLight = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaShipSeaLight=\", bFineShips, &bRefused);") && Has(Switches, "{ \"TheaterSeaShipSeaLight=\", \"0\", \"with FineShips\","), "the sea battle takes its switch only with the finer ships");
		Check(Before(Sea, "Stage->SetSeaLight(bShipSeaLight);", "Stage->SetFineShips(") && Before(Air, "Stage->SetSeaLight(FParse::Value(FCommandLine::Get(), TEXT(\"TheaterSeaShipSeaLight=\"), SeaLit, false) && SeaLit == TEXT(\"1\"));", "Stage->SetFineShips("), "both battles say so before their ships are laid");
		Check(Before(Sea, "Stage->SeaLitBy(BattleKey.Get());", "Stage->Advance(S.BattleT);") && Before(Air, "Stage->SeaLitBy(BattleKey.Get());", "Stage->Advance(S.Show.AirNow());"), "and give their sun each frame before the ships move");
		Check(Has(Head, "bSeaLitSteel = false;") && Has(Head, "return bSeaLitSteel && WornInk != nullptr;") && Has(Stage, "if (!SeaLitSteel() || !Sun)\n\t{\n\t\treturn;\n\t}"), "off, nothing is worked out");
		const size_t InkAt = Stage.find("UMaterialInterface* AAirStage::FineInk("), Asks = Stage.find("if (SeaLitSteel())", InkAt), Sets = Stage.find("TEXT(\"SeaLong\")", InkAt), Ends = Stage.find("return Hers;", InkAt);
		Check(InkAt != std::string::npos && InkAt < Asks && Asks < Sets && Sets < Ends && Sets == Stage.rfind("TEXT(\"SeaLong\")"), "and her ink is told nothing of it");
		const std::string Mesh = Text("/Battle/ShipFineMesh.cpp");
		const size_t InJob = Mesh.find("ShipFineCore::EvenShade(Mesh);"), InModel = Mesh.rfind("ShipFineCore::EvenShade(Mesh);"), Paints = Mesh.find("ShipFineCore::PaintAll(Mesh, Head->Paints"), Halves = Mesh.find("ShipFineCore::PaintAll(Mesh, Hers->Paints");
		Check(InJob != std::string::npos && InJob < Paints && Paints < InModel && InModel < Halves && Has(Stage, "MakeShared<FShipFineStore>(UnitsPerMetre, ShipPaint, Frost, WornInk != nullptr, SeaLitSteel());"), "her corners' shade is evened before she is painted, and only with the sea's light");
		const size_t Row = List.find("TEXT(\"shipsealight\"), EKind::Launch,");
		Check(Row != std::string::npos && List.find("TEXT(\"-TheaterSeaShipSeaLight=1\"),", Row) < List.find('\n', Row), "its row is on the release 2 list");
	}

	std::printf("%d checks passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
