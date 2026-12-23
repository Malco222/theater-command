// The worn steel's test (row "shipgrit": Battle/ShipGritCore.h, Battle/ShipGritInk.inl): what each finer ship's points hand the
// ink, and what the ink makes of them. No Unreal and no graphics chip; the ink is the shader's own text compiled as C++.
//
//   grit_test <Source/TheaterCommand> <Content/Models/Ships/Fine>
#include "chip.h"
#include "ship_file.h"

#include <filesystem>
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

	/** A half float's nearest to a number, as the mesh keeps its first texture coordinate. */
	float Halved(float X)
	{
		if (X == 0.0f) return 0.0f;
		int Power = 0;
		const float Share = std::frexp(X, &Power); // 0.5 to 1
		return std::ldexp(std::nearbyint(Share * 2048.0f), Power - 11);
	}

	struct Laid
	{
		float3 Colour, Finish, Lean;
	};
	Laid Lay(float3 At, float3 Face, float3 Paint, Kind What, float Pixel, float Her, float Strong)
	{
		Chip::ShipGritFns Ink;
		Laid Out;
		Out.Colour = Ink.Steel(At, Face, Paint, static_cast<float>(What), Pixel, Her, Strong, Out.Finish, Out.Lean);
		return Out;
	}
	bool Within(float3 Of, float Least, float Most)
	{
		return Of.x >= Least && Of.x <= Most && Of.y >= Least && Of.y <= Most && Of.z >= Least && Of.z <= Most; // (false for a NaN)
	}
	float Light(float3 Of) { return 0.2126f * Of.x + 0.7152f * Of.y + 0.0722f * Of.z; }
	/** The K'th of a run of places spread over her side, her works or her deck. */
	float Spread(int K, float Step, float Wide) { const float X = static_cast<float>(K) * Step; return (X - std::floor(X)) * Wide; }

	const Kind All[] = { Kind::Hull, Kind::Upper, Kind::Deck, Kind::Planks, Kind::Boot, Kind::Antifoul, Kind::Steel, Kind::Flight };
	const float3 Paints[] = { float3(0.093f, 0.112f, 0.133f), float3(0.150f, 0.178f, 0.202f), float3(0.065f, 0.074f, 0.082f), float3(0.271f, 0.216f, 0.141f), float3(0.013f, 0.014f, 0.017f), float3(0.147f, 0.028f, 0.019f), float3(0.027f, 0.031f, 0.034f), float3(0.076f, 0.089f, 0.100f) };
	const float3 Side(0.0f, 1.0f, 0.0f), Skyward(0.0f, 0.0f, 1.0f);
}

int main(int Count, char** Given)
{
	if (Count < 3)
	{
		std::fprintf(stderr, "grit_test <Source/TheaterCommand> <Content/Models/Ships/Fine>\n");
		return 2;
	}
	const std::string Source = Given[1], Folder = Given[2];

	std::printf("What a point hands the ink\n");
	{
		bool bBack = true;
		for (int Piece = 0; Piece <= ShipGritCore::Pieces; ++Piece)
		{
			for (int What = 0; What <= 8; ++What)
			{
				// (the shader's own way of taking it apart, off a half float, and a hair out as a triangle's middle may be)
				for (const float Off : { -0.02f, 0.0f, 0.02f })
				{
					const float U = Halved(ShipGritCore::MarkOf(static_cast<Kind>(What), Piece, 0.0).U) + Off;
					const float Whose = std::floor((U + 0.5f) / 16.0f);
					bBack = bBack && Whose == static_cast<float>(Piece) && std::fabs(U - 16.0f * Whose - static_cast<float>(What)) < 0.1f;
				}
			}
		}
		Check(bBack, "each kind on each piece comes back as it was given");
		Check(ShipGritCore::MarkOf(Kind::Hull, 9000, 0.0).U < 2048.0f && ShipGritCore::MarkOf(Kind::Hull, -1, 0.0).U == 1.0f, "a piece past the last, or none, is held");
		Check(std::fabs(Halved(ShipGritCore::MarkOf(Kind::Hull, 1, 12.345).V) - 12.345f) < 0.005f, "a pivot's height to half a centimetre");
		std::set<float> Chances;
		float Least = 1.0f, Most = 0.0f;
		bool bHeld = true;
		for (int Id = -3; Id < 120; ++Id)
		{
			const ShipGritCore::Worn Worn = ShipGritCore::WornOf(Id);
			Chances.insert(Worn.Her);
			Least = std::min(Least, Worn.Strong);
			Most = std::max(Most, Worn.Strong);
			bHeld = bHeld && Worn.Her >= 0.0f && Worn.Her < 8.0f && Worn.Strong >= 0.7f && Worn.Strong <= 1.0f;
		}
		Check(bHeld && Chances.size() > 100 && Least < 0.75f && Most > 0.95f, "no two ships alike, some worn less than others", std::to_string(Chances.size()) + " chances of 123");
	}

	std::printf("Every finer ship\n");
	{
		// (left as painted: men, their things, boats, ropes, glass, flags, aircraft, crates)
		const std::set<std::string> Left = { "canvas", "boat", "glass", "torn", "rope", "brass", "line", "red", "white", "cork", "bag", "suit", "shirt", "vest", "helmet", "skin", "flash", "ammo", "float",
			"flag_r", "flag_y", "flag_b", "flag_w", "lamp", "plane", "tarp", "crate", "khaki", "pack", "face", "wood", "green", "dodger", "recess" };
		int Ships = 0;
		for (const std::filesystem::directory_entry& Each : std::filesystem::directory_iterator(Folder))
		{
			if (Each.path().extension() != ".json") continue;
			const std::string Name = Each.path().stem().string();
			++Ships;
			for (const ShipFineCore::Form Which : { ShipFineCore::Form::Near, ShipFineCore::Form::Mid, ShipFineCore::Form::Far })
			{
				ShipFile Ship;
				const std::string Said = Name + "." + ShipFineCore::NameOf(Which);
				if (!Ship.Read(Folder, Name, Which))
				{
					Check(false, "reads", Said);
					continue;
				}
				std::string Unknown;
				for (size_t K = 0; K < Ship.Names.size(); ++K)
				{
					Unknown += Ship.Kinds[K] == Kind::None && !Left.count(Ship.Names[K]) ? " " + Ship.Names[K] : "";
				}
				Check(Unknown.empty(), "each of her paints is one the ink knows, or is left as painted", Said + ":" + Unknown);
				size_t Mixed = 0, Worn = 0;
				const std::vector<uint32_t>& Index = Ship.Mesh.Index;
				for (size_t K = 0; K + 2 < Index.size(); K += 3)
				{
					Mixed += Ship.KindAt(Index[K]) != Ship.KindAt(Index[K + 1]) || Ship.KindAt(Index[K]) != Ship.KindAt(Index[K + 2]) ? 1 : 0;
				}
				for (size_t K = 0; K < Ship.Mesh.Points; ++K)
				{
					Worn += Ship.KindAt(K) != Kind::None ? 1 : 0;
				}
				Check(Mixed == 0, "no plate of hers is of two kinds (between them the ink would read a third)", Said + ", " + std::to_string(Mixed));
				Check(Worn * 4 > Ship.Mesh.Points, "her steel and her decks are worn (a carrier's aircraft and a battleship's men are many of her points)", Said);
				Check(static_cast<int>(Ship.Mesh.Groups.size()) <= ShipGritCore::Pieces, "each of her pieces has a number of its own", Said);
			}
		}
		std::printf("  %d ships\n", Ships);
		Check(Ships >= 39, "all of them are there", std::to_string(Ships));
	}

	std::printf("What the ink makes of them\n");
	for (size_t K = 0; K < 8; ++K)
	{
		const Kind What = All[K];
		const float3 Paint = Paints[K];
		const std::string Name = "kind " + std::to_string(static_cast<int>(What));
		const bool bLying = What == Kind::Deck || What == Kind::Planks || What == Kind::Flight;
		const Laid None = Lay(float3(12.3f, 4.5f, 6.7f), bLying ? Skyward : Side, Paint, What, 0.03f, 1.5f, 0.0f);
		Check(None.Colour.x == Paint.x && None.Colour.y == Paint.y && None.Colour.z == Paint.z && None.Finish.x == 0.55f && None.Finish.y == 0.4f && None.Lean.x == 0.0f && None.Lean.z == 0.0f,
			"not worn at all, she is as she was drawn before", Name);
		bool bHeld = true, bWarm = true;
		double Sum = 0.0, Lightest = 0.0, Darkest = 10.0;
		constexpr int Points = 60000;
		for (int P = 0; P < Points; ++P)
		{
			const float3 At(Spread(P, 0.6180340f, 240.0f) - 120.0f, Spread(P, 0.7548777f, 30.0f) - 15.0f, What == Kind::Boot || What == Kind::Antifoul ? Spread(P, 0.5698403f, 9.0f) - 8.5f : Spread(P, 0.5698403f, 30.0f) - 0.5f);
			const float3 Face = bLying ? Skyward : (P % 7 == 0 ? float3(1.0f, 0.0f, 0.0f) : P % 11 == 0 ? float3(0.0f, 0.8f, 0.6f) : Side);
			const float Pixel = P % 3 == 0 ? 0.02f : P % 3 == 1 ? 0.2f : 2.0f;
			const Laid Of = Lay(At, Face, Paint, What, Pixel, 0.7f, 1.0f);
			bHeld = bHeld && Within(Of.Colour, 0.0f, 0.75f) && Of.Finish.x >= 0.1f && Of.Finish.x <= 0.9f && Of.Finish.y >= 0.0f && Of.Finish.y <= 0.8f && Within(Of.Lean, -0.2f, 0.2f);
			// (rust is told by being dark and warm: above the salt's reach no point has more of any colour than its paint, bar the
			// tone of its plate)
			if ((What == Kind::Hull || What == Kind::Upper) && At.z > 10.0f)
			{
				bWarm = bWarm && Of.Colour.x <= Paint.x * 1.30f + 0.002f && Of.Colour.y <= Paint.y * 1.30f + 0.002f && Of.Colour.z <= Paint.z * 1.30f + 0.002f;
			}
			const double Share = Light(Of.Colour) / Light(Paint);
			Sum += Share;
			Lightest = std::max(Lightest, Share);
			Darkest = std::min(Darkest, Share);
		}
		const double Mean = Sum / Points;
		std::printf("  %s: %.2f of its paint's light in the mean, %.2f to %.2f\n", Name.c_str(), Mean, Darkest, Lightest);
		Check(bHeld, "every number holds within what steel can be", Name);
		Check(bWarm, "rust never lights her up", Name);
		if (What != Kind::Boot && What != Kind::Antifoul)
		{
			Check(Mean > 0.66 && Mean < 0.99, "worn and darker, not black", Name + ", " + std::to_string(Mean));
		}
	}

	std::printf("From afar\n");
	for (const Kind What : { Kind::Hull, Kind::Upper, Kind::Deck, Kind::Planks, Kind::Flight })
	{
		// (what is finer than a point of the picture is drawn as its mean: a point's colour moves little as the ship slides by a
		// part of one, or the picture would crawl with sparks)
		const float3 Paint = Paints[static_cast<size_t>(What) - 1];
		const float3 Face = What == Kind::Deck || What == Kind::Planks || What == Kind::Flight ? Skyward : Side;
		std::string Said;
		bool bCalm = true;
		for (const float Pixel : { 0.05f, 0.3f, 1.0f, 3.0f })
		{
			double Moves = 0.0;
			constexpr int Points = 20000;
			for (int P = 0; P < Points; ++P)
			{
				const float3 At(Spread(P, 0.6180340f, 200.0f) - 100.0f, Spread(P, 0.7548777f, 24.0f) - 12.0f, Spread(P, 0.5698403f, 12.0f) + 0.5f);
				const float A = Light(Lay(At, Face, Paint, What, Pixel, 2.1f, 1.0f).Colour), B = Light(Lay(At + float3(0.5f * Pixel, 0.0f, 0.0f), Face, Paint, What, Pixel, 2.1f, 1.0f).Colour);
				Moves += std::fabs(A - B) / Light(Paint);
			}
			Moves /= Points;
			bCalm = bCalm && Moves < 0.06;
			Said += " " + std::to_string(Moves).substr(0, 5);
		}
		std::printf("  kind %d: half a point aside moves its light by%s of its paint's (points of 0.05, 0.3, 1 and 3 m)\n", static_cast<int>(What), Said.c_str());
		Check(bCalm, "half a point aside changes little", Said);
	}

	std::printf("The game's own lines\n");
	{
		const std::string Sea = ShipFile::Text(Source + "/Battle/SeaBattle.cpp"), Stage = ShipFile::Text(Source + "/Battle/AirStage.cpp"), Mesh = ShipFile::Text(Source + "/Battle/ShipFineMesh.cpp"),
			Rows = ShipFile::Text(Source + "/Release2Ship.cpp"), Air = ShipFile::Text(Source + "/Battle/AirBattle.cpp"), Switches = ShipFile::Text(Source + "/Battle/SeaLookSwitches.h");
		auto Has = [](const std::string& In, const char* What) { return In.find(What) != std::string::npos; };
		Check(Has(Sea, "bShipGrit = SeaLookSwitches::TakeOnOffWhere(SeaLook, \"TheaterSeaShipGrit=\", bFineShips, &bRefused);") && Has(Switches, "{ \"TheaterSeaShipGrit=\", \"0\", \"with FineShips\","),
			"the sea battle takes its switch only with the finer ships");
		Check(Has(Sea, "Stage->SetFineShips(true, NearMost, !ShotFolder.IsEmpty() && !bMonthScene, bShipGrit);") && !Has(Air, "SetFineShips"), "and hands it to its stage; the air scene never does");
		Check(Has(Stage, "if (bOn && bWorn)") && Has(Stage, "/Game/Campaign/Materials/M_ShipSteel.M_ShipSteel") && Has(Stage, "\tif (!WornInk)\n\t{\n\t\treturn SteelInk;\n\t}"), "without its material the ships keep their plain steel");
		Check(Has(Stage, "FineShips = MakeShared<FShipFineStore>(UnitsPerMetre, ShipPaint, Frost, WornInk != nullptr);") && Has(Mesh, "bMarks ? ShipFineParts::MarkOf(Mesh, *Head, K, Group, Pivots[Group].Z) : ShipGritCore::Mark()"),
			"and their points carry nothing");
		Check(Has(Rows, "TEXT(\"shipgrit\"), EKind::Launch,") && Has(Rows, "TEXT(\"-TheaterSeaShipGrit=1\"),"), "its row is on the release 2 list");
	}

	std::printf("%d checks passed, %d failed\n", Passed, Failed);
	return Failed == 0 ? 0 : 1;
}
