// The finer ships' cloud test: every packed mesh in Content/Models/Ships/Fine read by the game's own reader
// (Battle/ShipFineCore) and held to its .json; broken files refused; the paints' lists held to the older reader's; which
// file a ship is drawn with, which form she is shown in, and how her turrets train and fire (Battle/ShipTurrets).
// Tools/ship_fine/run.sh builds and runs it.  Usage: fine_core_test <Source/TheaterCommand> <Content/Models/Ships/Fine>
#include "Battle/LandJson.h"
#include "Battle/NavyKin.h"
#include "Battle/ShipFineCore.h"
#include "Battle/ShipTurrets.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>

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

	std::vector<uint8_t> Bytes(const std::filesystem::path& Path)
	{
		std::ifstream In(Path, std::ios::binary);
		return std::vector<uint8_t>(std::istreambuf_iterator<char>(In), {});
	}

	bool Unpack(const std::vector<uint8_t>& File, std::vector<uint8_t>& Out)
	{
		uint32_t Long = 0;
		const size_t From = ShipFineCore::PackedHead(File.data(), File.size(), Long);
		if (From == 0)
		{
			return false;
		}
		Out.assign(Long, 0);
		uLongf Got = Long;
		return uncompress(Out.data(), &Got, File.data() + From, static_cast<uLong>(File.size() - From)) == Z_OK && Got == Long;
	}

	/** Her still figures left out of her near form, as the living crew's rows do it (her crew file names each one's points):
	 *  every figure's plates go and nobody else's, and her runs still lie end to end. */
	void LeavesHerFigures(const std::filesystem::path& Crews, const std::string& Name, const ShipFineCore::Mesh& Near)
	{
		std::string Text, Error;
		LandJson::Json Crew;
		if (!LandJson::ReadFile((Crews / (Name + ".json")).string(), Text) || !LandJson::Parse(Text, Crew, Error))
		{
			Check(false, Name + ": her crew file reads (" + Error + ")");
			return;
		}
		Check(Crew["near_points"].Int() == static_cast<int>(Near.Points), Name + ": her crew file is this near form's (else run Tools/ship_crew's stations again)");
		std::vector<std::pair<uint32_t, uint32_t>> Runs;
		std::vector<uint8_t> His(Near.Points, 0);
		for (const LandJson::Json& Man : Crew["men"].Items)
		{
			const uint32_t First = static_cast<uint32_t>(Man["points"].At(0).Int()), Many = static_cast<uint32_t>(Man["points"].At(1).Int());
			Runs.emplace_back(First, Many);
			for (uint32_t K = First; K < First + Many && K < Near.Points; ++K) His[K] = 1;
		}
		uint32_t Theirs = 0, Shared = 0;
		for (size_t K = 0; K + 2 < Near.Index.size(); K += 3)
		{
			const int In = His[Near.Index[K]] + His[Near.Index[K + 1]] + His[Near.Index[K + 2]];
			Theirs += In == 3 ? 1 : 0;
			Shared += In == 1 || In == 2 ? 1 : 0;
		}
		ShipFineCore::Mesh Left = Near;
		const uint32_t Gone = ShipFineCore::LeaveOut(Left, Runs);
		Check(Shared == 0, Name + ": no plate hangs between a figure and his ship");
		Check(Gone == Theirs && Gone > Runs.size() * 100 && Left.Triangles == Near.Triangles - Gone && Left.Index.size() == static_cast<size_t>(Left.Triangles) * 3 && Left.Points == Near.Points, Name + ": her figures left out, and no more");
		uint32_t Next = 0;
		bool bInOrder = Left.Groups.size() == Near.Groups.size();
		for (const ShipFineCore::Range& Run : Left.Groups)
		{
			bInOrder = bInOrder && Run.FirstIndex == Next;
			Next = Run.FirstIndex + Run.Indices;
		}
		bool bNone = true;
		for (const uint32_t K : Left.Index) bNone = bNone && !His[K];
		Check(bInOrder && Next == Left.Triangles * 3 && bNone, Name + ": without them her runs lie end to end");
		// (runs past her points leave her as she is)
		ShipFineCore::Mesh Whole = Near;
		Check(ShipFineCore::LeaveOut(Whole, { { Near.Points + 5, 40 } }) == 0 && Whole.Index == Near.Index, Name + ": a run past her points takes nothing");
	}

	bool Same(const ShipFineCore::Mesh& A, const ShipFineCore::Mesh& B)
	{
		return A.Points == B.Points && A.Triangles == B.Triangles && A.Index == B.Index && A.At == B.At;
	}

	/** The last sixth of her at the bow (-X in the game's frame), drawn from abeam and from 35 degrees off the bow, both sides,
	 *  at five points of the picture a metre: the largest share of a picture where what lies foremost shows its back. */
	double BackShare(const ShipFineCore::Mesh& Mesh)
	{
		std::vector<uint32_t> Drawn(Mesh.Index.size());
		ShipFineCore::Turned(Mesh, Drawn.data());
		const double Fine = 5.0, Long = static_cast<double>(Mesh.Most[0]) - Mesh.Least[0], Foremost = Mesh.Least[0];
		double Worst = 0.0;
		for (const double Bearing : { 90.0, -90.0, 55.0, -55.0 })
		{
			// the look runs aft and across; Right lies square to it, and each point's place on the picture is counted from the stem
			const double Turn = Bearing * 3.14159265358979 / 180.0;
			const double Look[2] = { std::cos(Turn), std::sin(Turn) }, Right[2] = { Look[1], -Look[0] };
			const double Way = Right[0] > 0.0 ? 1.0 : -1.0;
			const int Wide = static_cast<int>(Long * 0.17 * Fine * std::fabs(Right[0])) + 1, High = static_cast<int>(16.0 * Fine);
			std::vector<double> Depth(static_cast<size_t>(Wide) * static_cast<size_t>(High), 1e9);
			std::vector<int8_t> Shows(Depth.size(), 0);
			for (size_t K = 0; K + 2 < Drawn.size(); K += 3)
			{
				double X[3], Y[3], Z[3];
				for (size_t Corner = 0; Corner < 3; ++Corner)
				{
					const float* P = &Mesh.At[static_cast<size_t>(Drawn[K + Corner]) * 3];
					X[Corner] = Way * Fine * ((P[0] - Foremost) * Right[0] + P[1] * Right[1]);
					Y[Corner] = Fine * P[2];
					Z[Corner] = P[0] * Look[0] + P[1] * Look[1];
				}
				const double Twice = (X[1] - X[0]) * (Y[2] - Y[0]) - (Y[1] - Y[0]) * (X[2] - X[0]);
				if (Twice == 0.0) continue;
				// (seen from its face its corners run one way over the picture, from its back the other; Way mirrors the picture)
				const int8_t Side = Twice * Way < 0.0 ? 1 : -1;
				const int Left = std::max(0, static_cast<int>(std::floor(std::min({ X[0], X[1], X[2] })))), Last = std::min(Wide - 1, static_cast<int>(std::ceil(std::max({ X[0], X[1], X[2] }))));
				const int Low = std::max(0, static_cast<int>(std::floor(std::min({ Y[0], Y[1], Y[2] })))), Top = std::min(High - 1, static_cast<int>(std::ceil(std::max({ Y[0], Y[1], Y[2] }))));
				for (int Row = Low; Row <= Top; ++Row)
				{
					for (int Column = Left; Column <= Last; ++Column)
					{
						const double Px = Column + 0.5, Py = Row + 0.5;
						const double A = ((X[1] - Px) * (Y[2] - Py) - (Y[1] - Py) * (X[2] - Px)) / Twice;
						const double B = ((X[2] - Px) * (Y[0] - Py) - (Y[2] - Py) * (X[0] - Px)) / Twice;
						const double C = 1.0 - A - B;
						if (A < 0.0 || B < 0.0 || C < 0.0) continue;
						const double Far = A * Z[0] + B * Z[1] + C * Z[2];
						const size_t Here = static_cast<size_t>(Row) * static_cast<size_t>(Wide) + static_cast<size_t>(Column);
						if (Far < Depth[Here])
						{
							Depth[Here] = Far;
							Shows[Here] = Side;
						}
					}
				}
			}
			const double Backs = static_cast<double>(std::count(Shows.begin(), Shows.end(), static_cast<int8_t>(-1)));
			const double Faces = static_cast<double>(std::count(Shows.begin(), Shows.end(), static_cast<int8_t>(1)));
			Worst = std::max(Worst, Backs + Faces > 0.0 ? Backs / (Backs + Faces) : 1.0);
		}
		return Worst;
	}

	void Files(const std::filesystem::path& Folder)
	{
		int Ships = 0;
		double Largest = 0.0;
		for (const auto& Each : std::filesystem::directory_iterator(Folder))
		{
			if (Each.path().extension() != ".json")
			{
				continue;
			}
			++Ships;
			const std::string Name = Each.path().stem().string();
			std::string Text, Error;
			LandJson::Json Said;
			Check(LandJson::ReadFile(Each.path().string(), Text) && LandJson::Parse(Text, Said, Error), Name + ": her .json reads (" + Error + ")");
			const LandJson::Json& Turrets = Said["turrets"];
			Check(Said["colours"].Count() == Said["paint_names"].Count() && Said["colours"].Count() > 8, Name + ": a name for every paint");
			std::vector<std::string> PaintNames;
			for (const LandJson::Json& One : Said["paint_names"].Items) PaintNames.push_back(One.Str());
			ShipFineCore::Paints Paints;
			for (size_t K = 0; K < PaintNames.size(); ++K) Paints.Colours.push_back({ 0.2f, 0.3f, 0.4f, 1.0f });
			Paints.Names(PaintNames);
			uint32_t Before = 0xffffffffu;
			for (const ShipFineCore::Form Which : { ShipFineCore::Form::Near, ShipFineCore::Form::Mid, ShipFineCore::Form::Far })
			{
				const std::string Form = ShipFineCore::NameOf(Which);
				const std::string Told = Name + " " + Form;
				const std::vector<uint8_t> Packed = Bytes(Folder / (Name + "." + Form + ".shp"));
				std::vector<uint8_t> Raw;
				ShipFineCore::Mesh Mesh;
				if (!Unpack(Packed, Raw) || !ShipFineCore::Read(Raw.data(), Raw.size(), Mesh))
				{
					Check(false, Told + ": reads");
					continue;
				}
				const LandJson::Json& Counts = Said["forms"][Form];
				Check(Mesh.Points == static_cast<uint32_t>(Counts["points"].Int()) && Mesh.Triangles == static_cast<uint32_t>(Counts["triangles"].Int()), Told + ": as many points and triangles as her .json says");
				Check(Mesh.Triangles < Before, Told + ": lighter than the form before it");
				Before = Mesh.Triangles;
				Check(Mesh.Groups.size() == 1 + 2 * Turrets.Count(), Told + ": a run for her hull and two for each turret");
				// her groups follow one another and leave no triangle out
				uint32_t Next = 0;
				bool bInOrder = true;
				for (const ShipFineCore::Range& Run : Mesh.Groups)
				{
					if (Run.Indices == 0) continue;
					bInOrder = bInOrder && Run.FirstIndex == Next && Run.LeastPoint <= Run.MostPoint && Run.MostPoint < Mesh.Points;
					Next = Run.FirstIndex + Run.Indices;
				}
				Check(bInOrder && Next == Mesh.Triangles * 3, Told + ": her runs lie end to end over every triangle");
				const ShipFineCore::Range Whole = Mesh.Between(0, static_cast<int>(Mesh.Groups.size()) - 1);
				Check(Whole.FirstIndex == 0 && Whole.Indices == Mesh.Triangles * 3, Told + ": the whole of her is one run");
				Check(Mesh.Between(5000, 5001).Indices == 0, Told + ": no run past her last");
				// her box, and her length and beam
				float Least[3] = { 1e9f, 1e9f, 1e9f }, Most[3] = { -1e9f, -1e9f, -1e9f };
				bool bUnit = true;
				for (size_t K = 0; K < Mesh.Points; ++K)
				{
					double Long = 0.0;
					for (size_t Axis = 0; Axis < 3; ++Axis)
					{
						Least[Axis] = std::min(Least[Axis], Mesh.At[K * 3 + Axis]);
						Most[Axis] = std::max(Most[Axis], Mesh.At[K * 3 + Axis]);
						Long += Mesh.Facing[K * 3 + Axis] * Mesh.Facing[K * 3 + Axis] / (127.0 * 127.0);
					}
					bUnit = bUnit && Long > 0.9 && Long < 1.1;
				}
				bool bBox = true;
				for (int Axis = 0; Axis < 3; ++Axis) bBox = bBox && std::fabs(Least[Axis] - Mesh.Least[Axis]) < 0.01f && std::fabs(Most[Axis] - Mesh.Most[Axis]) < 0.01f;
				Check(bBox, Told + ": her box holds her points and no more");
				Check(bUnit, Told + ": every facing is one long");
				const double Long = Said["length"].Num();
				Check(Long <= 0.0 || (Most[0] - Least[0] > Long * 0.95 && Most[0] - Least[0] < Long * 1.08), Told + ": as long as she is said to be");
				// every triangle shows the engine its outer side: the rule is FMiniatureMesh::Face's, (B - C) x (A - C) along
				// the facing (a handful of the modeller's own slivers, under 0.01 percent of her plating, lie against theirs)
				std::vector<uint32_t> Drawn(Mesh.Index.size());
				ShipFineCore::Turned(Mesh, Drawn.data());
				double Plating = 0.0, Inside = 0.0;
				for (size_t K = 0; K + 2 < Drawn.size(); K += 3)
				{
					const float* P[3];
					double Out[3] = { 0.0, 0.0, 0.0 };
					for (size_t Corner = 0; Corner < 3; ++Corner)
					{
						P[Corner] = &Mesh.At[static_cast<size_t>(Drawn[K + Corner]) * 3];
						for (size_t Axis = 0; Axis < 3; ++Axis) Out[Axis] += Mesh.Facing[static_cast<size_t>(Drawn[K + Corner]) * 3 + Axis];
					}
					double U[3], V[3];
					for (size_t Axis = 0; Axis < 3; ++Axis)
					{
						U[Axis] = static_cast<double>(P[1][Axis]) - P[2][Axis];
						V[Axis] = static_cast<double>(P[0][Axis]) - P[2][Axis];
					}
					const double Way[3] = { U[1] * V[2] - U[2] * V[1], U[2] * V[0] - U[0] * V[2], U[0] * V[1] - U[1] * V[0] };
					const double Area = std::sqrt(Way[0] * Way[0] + Way[1] * Way[1] + Way[2] * Way[2]) / 2.0;
					Plating += Area;
					if (Way[0] * Out[0] + Way[1] * Out[1] + Way[2] * Out[2] < 0.0) Inside += Area;
				}
				Check(Plating > 100.0 && Inside < Plating * 1e-4, Told + ": her plates drawn from outside (" + std::to_string(Inside) + " of " + std::to_string(Plating) + " square metres are not)");
				// her bow is closed: seen from abeam and from off the bow, both sides, what lies foremost shows its face. (Where a
				// plate is missing or looks inward one sees the back of what is behind it. Mid and far are made from near; their
				// simpler shapes pinch a sliver here and there, so near alone is held to it.)
				if (Which == ShipFineCore::Form::Near)
				{
					const double Backs = BackShare(Mesh);
					Check(Backs < 0.01, Told + ": her bow is closed (" + std::to_string(Backs * 100.0) + " percent of it shows a back)");
					LeavesHerFigures(Folder.parent_path() / "Crew", Name, Mesh);
				}
				// her paint has clean edges at the waterline (Tools/ship_paint_lines.py): no red over the foot of the black band,
				// and the band the same height from bow to stern. A ship that rears up to sink shows all of it.
				{
					const auto Named = [&PaintNames](const char* Asked) { return static_cast<int>(std::find(PaintNames.begin(), PaintNames.end(), Asked) - PaintNames.begin()); };
					const int Red = Named("antifoul"), Black = Named("boot");
					float RedTop = -1e9f, BlackFoot = 1e9f, BlackTop = -1e9f;
					for (size_t K = 0; K < Mesh.Groups[0].Indices; ++K)
					{
						const size_t Corner = Mesh.Index[Mesh.Groups[0].FirstIndex + K];
						const float High = Mesh.At[Corner * 3 + 2];
						if (Mesh.Paint[Corner] == Red) RedTop = std::max(RedTop, High);
						if (Mesh.Paint[Corner] == Black)
						{
							BlackFoot = std::min(BlackFoot, High);
							BlackTop = std::max(BlackTop, High);
						}
					}
					Check(RedTop < BlackFoot + 0.03f && BlackTop > BlackFoot + 0.5f && BlackTop < BlackFoot + 1.0f,
						Told + ": clean lines of paint at her waterline (red to " + std::to_string(RedTop) + " m, black from " + std::to_string(BlackFoot) + " to " + std::to_string(BlackTop) + ")");
				}
				// each turret's guns lie ahead of her house, where the game's own frame has it (her bow at -X)
				for (size_t K = 0; K < Turrets.Count(); ++K)
				{
					const LandJson::Json& Turret = Turrets.At(K);
					const ShipFineCore::Range& House = Mesh.Groups[1 + 2 * K];
					const ShipFineCore::Range& Guns = Mesh.Groups[2 + 2 * K];
					Check(House.Indices > 0 && Guns.Indices > 0, Told + ": " + Turret["name"].Str() + " has a house and guns");
					const double Muzzle[3] = { -Turret["muzzles"].At(0).At(0).Num(), -Turret["muzzles"].At(0).At(1).Num(), Turret["muzzles"].At(0).At(2).Num() };
					double Near = 1e9, Far = 0.0;
					const double Pivot[2] = { -Turret["pivot"].At(0).Num(), -Turret["pivot"].At(1).Num() };
					for (uint32_t I = Guns.FirstIndex; I < Guns.FirstIndex + Guns.Indices; ++I)
					{
						const float* P = &Mesh.At[static_cast<size_t>(Mesh.Index[I]) * 3];
						Near = std::min(Near, std::hypot(std::hypot(P[0] - Muzzle[0], P[1] - Muzzle[1]), P[2] - Muzzle[2]));
						Far = std::max(Far, std::hypot(P[0] - Pivot[0], P[1] - Pivot[1]));
					}
					Check(Near < 1.6, Told + ": " + Turret["name"].Str() + "'s first muzzle is at the end of a barrel");
					Check(Far < 30.0, Told + ": " + Turret["name"].Str() + "'s guns stay by her house");
				}
				// painted: her steel's finish in steel's half, the rest 255
				std::vector<ShipFineCore::Coat> Coats;
				ShipPaintCore::Options Options;
				Options.bShade = true;
				ShipFineCore::PaintAll(Mesh, Paints, Options, Coats);
				bool bCoat = Coats.size() == Mesh.Points;
				for (size_t K = 0; bCoat && K < Coats.size(); ++K)
				{
					const size_t Kind = std::min<size_t>(Mesh.Paint[K], PaintNames.size() - 1);
					bCoat = Coats[K].Colour.R >= 0.0f && Coats[K].Colour.R <= 1.0f && (Paints.Metal[Kind] ? Coats[K].Finish <= 128 : Coats[K].Finish == 255);
				}
				Check(bCoat, Told + ": painted, her steel in steel's finish");
				if (Which == ShipFineCore::Form::Far)
				{
					// broken files: cut short, one byte longer, and bytes changed here and there (never a read past the end:
					// run.sh builds this once with the address checker)
					ShipFineCore::Mesh Broken;
					bool bRefused = true;
					for (size_t Cut = 0; Cut < Raw.size(); Cut += std::max<size_t>(Raw.size() / 23, 1))
					{
						bRefused = bRefused && !ShipFineCore::Read(Raw.data(), Cut, Broken) && Broken.Points == 0;
					}
					std::vector<uint8_t> Longer = Raw;
					Longer.push_back(0);
					bRefused = bRefused && !ShipFineCore::Read(Longer.data(), Longer.size(), Broken) && !ShipFineCore::Read(nullptr, 100, Broken);
					Check(bRefused, Told + ": a mesh cut short or too long is refused");
					uint32_t Seed = 12345;
					for (int Try = 0; Try < 60; ++Try)
					{
						std::vector<uint8_t> Bent = Raw;
						for (int Hit = 0; Hit < 3; ++Hit)
						{
							Seed = Seed * 1664525u + 1013904223u;
							Bent[Try < 20 ? Seed % 36u : Seed % Bent.size()] ^= static_cast<uint8_t>(1u + (Seed >> 24) % 255u);
						}
						if (ShipFineCore::Read(Bent.data(), Bent.size(), Broken))
						{
							for (const uint32_t Corner : Broken.Index)
							{
								if (Corner >= Broken.Points)
								{
									Check(false, Told + ": a corner past the points let through");
									break;
								}
							}
						}
					}
				}
				Largest = std::max(Largest, static_cast<double>(Mesh.Triangles));
				ShipFineCore::Mesh Again;
				Check(ShipFineCore::Read(Raw.data(), Raw.size(), Again) && Same(Again, Mesh), Told + ": read twice, the same");
			}
		}
		Check(Ships >= 33, "all the finer ships are here");
		std::printf("  %d ships, the finest %.0f triangles\n", Ships, Largest);
		uint32_t Long = 1;
		const uint8_t Not[12] = { 'S', 'H', 'P', '2', 40, 0, 0, 0, 1, 2, 3, 4 };
		const uint8_t Huge[12] = { 'S', 'H', 'P', '1', 255, 255, 255, 255, 1, 2, 3, 4 };
		Check(ShipFineCore::PackedHead(Not, 12, Long) == 0 && ShipFineCore::PackedHead(Huge, 12, Long) == 0 && ShipFineCore::PackedHead(Huge, 3, Long) == 0, "a file that is not one of these is not unpacked");
	}

	/** The names in a TSet<FString> written out in the older reader, from Mark to its closing brace. */
	std::set<std::string> Listed(const std::string& Text, const std::string& Mark)
	{
		std::set<std::string> Out;
		const size_t From = Text.find(Mark);
		if (From == std::string::npos) return Out;
		const size_t To = Text.find("};", From);
		size_t At = From;
		while ((At = Text.find("TEXT(\"", At)) != std::string::npos && At < To)
		{
			At += 6;
			Out.insert(Text.substr(At, Text.find('"', At) - At));
		}
		return Out;
	}

	void PaintLists(const std::filesystem::path& Source)
	{
		std::string Text;
		Check(LandJson::ReadFile((Source / "Campaign/CampaignMiniatures.cpp").string(), Text), "the older reader's text");
		const std::set<std::string> Metal = Listed(Text, "static const TSet<FString> Metal = {"), Coat = Listed(Text, "static const TSet<FString> Coat = {");
		Check(!Metal.empty() && !Coat.empty(), "the older reader's two lists found");
		std::set<std::string> Every = Metal;
		Every.insert(Coat.begin(), Coat.end());
		for (const char* More : { "planks", "canvas", "glass", "rope", "lino", "skin", "gunmetal" }) Every.insert(More);
		const std::vector<std::string> Names(Every.begin(), Every.end());
		ShipFineCore::Paints Paints;
		Paints.Names(Names);
		for (size_t K = 0; K < Names.size(); ++K)
		{
			Check(Paints.Metal[K] == (Metal.count(Names[K]) > 0) && Paints.Coat[K] == (Coat.count(Names[K]) > 0) && Paints.Planks[K] == (Names[K] == "planks"),
				"paint " + Names[K] + ": steel, coat or planks as the older reader has it");
		}
	}

	/** "BCA27A" as the engine reads it: linear light. */
	ShipPaintCore::Linear HexLinear(const std::string& Hex)
	{
		const unsigned long Said = std::strtoul(Hex.c_str(), nullptr, 16);
		const auto One = [Said](int Shift)
		{
			const double V = static_cast<double>((Said >> Shift) & 255u) / 255.0;
			return static_cast<float>(V <= 0.04045 ? V / 12.92 : std::pow((V + 0.055) / 1.055, 2.4));
		};
		return { One(16), One(8), One(0), 1.0f };
	}

	/** Her decks as the air battles' lens can show them (Paints::ForTheAir), on every finer ship the game has. */
	void AirDecks(const std::filesystem::path& Source, const std::filesystem::path& Folder)
	{
		const auto Bright = [](const ShipPaintCore::Linear& Of) { return 0.2126f * Of.R + 0.7152f * Of.G + 0.0722f * Of.B; };
		int Ships = 0, Paled = 0, Kept = 0;
		bool bHeld = true, bWood = true, bMarks = true, bRest = true, bLines = true;
		for (const std::filesystem::directory_entry& Entry : std::filesystem::directory_iterator(Folder))
		{
			std::string Text, Wrong;
			LandJson::Json File;
			if (Entry.path().extension() != ".json" || !LandJson::ReadFile(Entry.path().string(), Text) || !LandJson::Parse(Text, File, Wrong))
			{
				continue;
			}
			ShipFineCore::Paints Paints;
			std::vector<std::string> Names;
			for (const LandJson::Json& Each : File["colours"].Items) Paints.Colours.push_back(HexLinear(Each.Str("")));
			for (const LandJson::Json& Each : File["paint_names"].Items) Names.push_back(Each.Str(""));
			Paints.Names(Names);
			const std::vector<ShipPaintCore::Linear> Was = Paints.Colours;
			Paints.ForTheAir(Names);
			++Ships;
			float Deck = 0.0f, Line = 0.0f;
			for (size_t K = 0; K < Was.size() && K < Names.size(); ++K)
			{
				const ShipPaintCore::Linear &Old = Was[K], &New = Paints.Colours[K];
				const bool bSame = Old.R == New.R && Old.G == New.G && Old.B == New.B;
				if (Names[K] == "planks" || Names[K] == "flight")
				{
					bHeld = bHeld && Bright(New) <= 0.1251f && Bright(New) <= Bright(Old) + 1e-6f;
					bSame ? ++Kept : ++Paled;
					bHeld = bHeld && bSame == (Bright(Old) <= 0.09f);
					// (still wood: as warm in its order, red over green over blue, and none of them gone)
					bWood = bWood && (bSame || ((New.R > New.G) == (Old.R > Old.G) && (New.G > New.B) == (Old.G > Old.B) && New.B > 0.04f));
					Deck = std::max(Deck, Bright(New));
				}
				else if (Names[K] == "red" || Names[K] == "white" || Names[K] == "line")
				{
					bMarks = bMarks && New.R == 0.5f * Old.R && New.G == 0.5f * Old.G && New.B == 0.5f * Old.B;
					Line = Names[K] == "line" ? Bright(New) : Line;
				}
				else
				{
					bRest = bRest && bSame;
				}
			}
			bLines = bLines && Line > 2.0f * Deck;
		}
		Check(Ships > 30 && Paled > 30 && Kept > 3, "every ship's decks looked at, pale ones and dark");
		Check(bHeld, "the air battles' decks: pale wood held under the lens's flat part, a dark deck as it was");
		Check(bWood, "and still wood, no grey");
		Check(bMarks && bLines, "the red, the white and the lines at half their light, the lines still twice as bright as the deck");
		Check(bRest, "and no other paint touched");
		std::string Air, Sea, Store;
		Check(LandJson::ReadFile((Source / "Battle/AirBattle.cpp").string(), Air) && LandJson::ReadFile((Source / "Battle/SeaBattle.cpp").string(), Sea)
			&& LandJson::ReadFile((Source / "Battle/ShipFineMesh.cpp").string(), Store), "the scenes' text");
		const size_t Fine = Air.find("Stage->SetFineShips("), Asked = Air.find("Stage->PaintDecksForTheAir()"), Laid = Air.find("The ships as the battle lays them");
		Check(Fine != std::string::npos && Asked != std::string::npos && Laid != std::string::npos && Fine < Asked && Asked < Laid, "asked for once her finer ships are on, before one is laid");
		Check(Air.find("!S.Board.bNight && !FParse::Param(FCommandLine::Get(), TEXT(\"TheaterAirPaleDecks\")) && Stage->PaintDecksForTheAir()") != std::string::npos, "by day, and never with -TheaterAirPaleDecks");
		Check(Sea.find("PaintDecksForTheAir") == std::string::npos, "never at sea");
		const size_t Named = Store.find("Paints.Names(PaintNames);"), Toned = Store.find("Paints.ForTheAir(PaintNames);"), Black = Store.find("Paints.Palette.Soot = ");
		Check(Named < Toned && Toned < Black && Black != std::string::npos, "each ship's paints toned as she is read");
	}

	/** What draws her takes her corners from Turned alone: Index itself is only read to find each point's group. */
	void Corners(const std::filesystem::path& Source)
	{
		std::string Text, Face;
		Check(LandJson::ReadFile((Source / "Battle/ShipFineMesh.cpp").string(), Text) && LandJson::ReadFile((Source / "Campaign/CampaignMiniatures.cpp").string(), Face), "the drawing's text");
		const auto Times = [&Text](const std::string& What)
		{
			int Met = 0;
			for (size_t At = Text.find(What); At != std::string::npos; At = Text.find(What, At + What.size())) ++Met;
			return Met;
		};
		Check(Times("ShipFineCore::Turned(Mesh, ") == 2, "her buffers and her halves both take their corners turned");
		Check(Times("Mesh.Index[") == 2 && Times("GroupOf[static_cast<int32>(Mesh.Index[I])]") == 1 && Times("ApartBoxes[Piece] += ShipFineParts::At(Mesh, static_cast<int32>(Mesh.Index[I]))") == 1
			&& Times("Mesh.Index.data()") == 1 && Times("ShipDecks::Of(Mesh.At.data(), Mesh.At.size() / 3, Mesh.Index.data(), Mesh.Index.size())") == 1,
			"and nothing else hands them on as the file has them (but to the reading of her decks' heights and to the boxes of the guns that turn, which have no sides)");
		Check(Face.find("(Vertices[B] - Vertices[C]) ^ (Vertices[A] - Vertices[C])") != std::string::npos, "the older models' rule is the one this test holds her to");
	}

	/** The five navies' boats that stand on the plain boat's hull: which nation sails which, and that every place the battle
	 *  measured off the plain boat (her men's, her deck gun's, her flag's, her periscopes') is where it was. */
	void Boats(const std::filesystem::path& Folder)
	{
		const auto Has = [&Folder](const std::string& Name) { return std::filesystem::exists(Folder / (Name + ".json")); };
		const auto PlainOnly = [](const std::string& Name) { return Name == "Submarine"; };
		const auto BoatOf = [&Has](const char* Nation) { return ShipFineCore::NameFor("ss", Nation, 3 * 64 + 1, "Submarine", Has); };
		static const char* const Sails[][2] = { { "UK", "UK" }, { "GBR", "UK" }, { "CAN", "UK" }, { "JPN", "JAP" }, { "JAP", "JAP" }, { "ITA", "ITA" }, { "FRA", "FRA" }, { "FFR", "FRA" }, { "SOV", "SOV" } };
		for (const auto& Each : Sails)
		{
			Check(BoatOf(Each[0]) == std::string("Submarine_") + Each[1], std::string(Each[0]) + "'s boat is her own navy's (" + BoatOf(Each[0]) + ")");
		}
		for (const char* Nation : { "NLD", "NOR", "GRC", "POL", "SWE" })
		{
			Check(BoatOf(Nation) == "Submarine", std::string(Nation) + " sails the plain boat (" + BoatOf(Nation) + ")");
		}
		Check(ShipFineCore::NameFor("ss", "UK", 65, "Submarine", PlainOnly) == "Submarine", "without a file of her own a boat is the plain one");
		Check(ShipFineCore::NameFor("ss", "UK", 65, "Submarine_USA", Has) == "Submarine_USA", "a boat whose older model is not the plain one keeps to it");

		const auto Said = [&Folder](const std::string& Name)
		{
			std::string Text, Error;
			LandJson::Json Out;
			Check(LandJson::ReadFile((Folder / (Name + ".json")).string(), Text) && LandJson::Parse(Text, Out, Error), Name + " reads");
			return Out;
		};
		const auto Apart = [](const LandJson::Json& A, const LandJson::Json& B)
		{
			const std::vector<double> P = LandJson::Numbers(A), Q = LandJson::Numbers(B);
			double Most = P.size() == Q.size() && !P.empty() ? 0.0 : 1e9;
			for (size_t K = 0; K < P.size() && K < Q.size(); ++K) Most = std::max(Most, std::fabs(P[K] - Q[K]));
			return Most;
		};
		const LandJson::Json Plain = Said("Submarine");
		for (const char* Navy : { "UK", "JAP", "ITA", "FRA", "SOV" })
		{
			const std::string Name = std::string("Submarine_") + Navy;
			const LandJson::Json Hers = Said(Name);
			Check(Hers["length"].Num() == Plain["length"].Num() && Hers["beam"].Num() == Plain["beam"].Num() && Apart(Hers["waterline"], Plain["waterline"]) < 1e-6, Name + ": the plain boat's length, beam and waterline");
			const LandJson::Json &Gun = Hers["turrets"].Items.at(0), &Was = Plain["turrets"].Items.at(0);
			Check(Hers["turrets"].Count() == 1 && Apart(Gun["pivot"], Was["pivot"]) < 1e-3 && Apart(Gun["guns"]["pivot"], Was["guns"]["pivot"]) < 1e-3 && Apart(Gun["limits"], Was["limits"]) < 1e-6, Name + ": her deck gun is where its crew stand");
			Check(Hers["sockets"].Count() == Plain["sockets"].Count(), Name + ": as many places as the plain boat");
			for (const LandJson::Json& Place : Plain["sockets"].Items)
			{
				const std::string Called = Place["name"].Str();
				const auto Found = std::find_if(Hers["sockets"].Items.begin(), Hers["sockets"].Items.end(), [&Called](const LandJson::Json& One) { return One["name"].Str() == Called; });
				// (her light gun stands on a platform of her own: the muzzle within a metre of the plain boat's)
				Check(Found != Hers["sockets"].Items.end() && Apart((*Found)["at"], Place["at"]) < (Called == "aa.1" ? 1.0 : 1e-3), Name + ": " + Called + " is where the battle looks for it");
			}
		}
	}

	void Names(const std::filesystem::path& Folder)
	{
		const auto Has = [&Folder](const std::string& Name) { return std::filesystem::exists(Folder / (Name + ".json")); };
		const auto None = [](const std::string&) { return false; };
		Check(ShipFineCore::NameFor("bb", "USA", 64, "Battleship_USA", None).empty(), "no file: the older model");
		for (const char* Class : { "bb", "bc", "ca", "cl", "dd", "de", "cv" })
		{
			for (const char* Nation : { "USA", "JPN", "GER", "UK", "FRA", "ITA", "NLD", "NOR" })
			{
				const std::string Hers = ShipFineCore::NameFor(Class, Nation, 3 * 64 + 1, "", Has);
				Check(!Hers.empty() && Has(Hers), std::string(Nation) + " " + Class + " has a finer ship (" + Hers + ")");
			}
		}
		Check(ShipFineCore::NameFor("ss", "GER", 5, "Submarine_GER", Has) == "Submarine_GER" && ShipFineCore::NameFor("mv", "UK", 5, "Freighter", Has) == "Freighter", "a boat and a merchant keep their own names");
		Check(ShipFineCore::NameFor("ss", "GER", 5, "NoSuchBoat", Has).empty(), "and one without a finer file her older model");
		Check(ShipFineCore::NameFor("bb", "JAP", 9 * 64, "", Has) == "Yamato" && ShipFineCore::NameFor("bb", "JPN", 9 * 64, "", Has) == "Yamato", "both ways of writing Japan's name");
		// a ship with a name of her own (the air battles over Oahu and Midway): that very ship, or one of her own size, or none
		const auto SizeOf = [&Folder](const std::string& Name)
		{
			std::string Text;
			LandJson::ReadFile((Folder / (Name + ".json")).string(), Text);
			auto Number = [&Text](const char* Key)
			{
				const size_t At = Text.find(std::string("\"") + Key + "\":");
				return At == std::string::npos ? 0.0 : std::atof(Text.c_str() + At + std::strlen(Key) + 3);
			};
			return std::pair<double, double>(Number("length"), Number("beam"));
		};
		const struct { const char *Name, *Class, *Nation; double Long, Beam; const char* Wants; } Named[] = {
			{ "Akagi", "cv", "JAP", 260.7, 31.3, "Akagi" }, { "Kaga", "cv", "JAP", 247.6, 32.5, "Kaga" }, { "Soryu", "cv", "JAP", 227.5, 21.3, "Soryu" }, { "Hiryu", "cv", "JAP", 227.4, 22.3, "Hiryu" },
			{ "Haruna", "bb", "JAP", 222.0, 31.0, "" }, { "Tone", "ca", "JAP", 201.6, 19.4, "Cruiser_JAP" }, { "Arizona", "bb", "USA", 185.3, 32.4, "Arizona" }, { "Pennsylvania", "bb", "USA", 185.3, 32.4, "Arizona" },
			{ "West Virginia", "bb", "USA", 190.3, 29.7, "Arizona" }, { "Utah", "ag", "USA", 158.1, 32.3, "" }, { "St. Louis", "ca", "USA", 185.4, 18.8, "Cruiser_USA" }, { "San Francisco", "ca", "USA", 179.2, 18.8, "Cruiser_USA" },
			{ "Cassin", "dd", "USA", 104.0, 10.6, "" }, { "Hornet", "cv", "USA", 247.0, 28.0, "Yorktown" }, { "Tautog", "ss", "USA", 93.6, 8.3, "Submarine_USA" }, { "Narwhal", "ss", "USA", 113.1, 10.1, "" } };
		for (const auto& Ship : Named)
		{
			for (int Id : { 1, 7, 64, 130 })
			{
				const std::string Old = std::string(Ship.Class) == "ss" ? "Submarine_USA" : "";
				const std::string Hers = ShipFineCore::NameForNamed(Ship.Name, Ship.Class, Ship.Nation, Id, Old, Ship.Long, Ship.Beam, Has, SizeOf);
				Check(Hers == Ship.Wants, std::string(Ship.Name) + " is drawn as " + (*Ship.Wants ? Ship.Wants : "the older model fitted to her") + " (" + Hers + ")");
			}
		}
		Check(ShipFineCore::NameForNamed("Akagi", "cv", "JAP", 1, "", 260.7, 31.3, None, SizeOf).empty(), "and with no files every named ship her older model");
		// the dominions and India sail Britain's ships and Vichy and Free France France's, as the rules' own list of kin says
		std::string Data;
		Check(LandJson::ReadFile((Folder / "../../../../../../data/campaign/arsenal.json").string(), Data), "the rules' list of kin");
		const size_t From = Data.find("\"kin\":"), Until = Data.find('}', From);
		int Kin = 0;
		for (size_t At = Data.find(": \"", From + 6); From != std::string::npos && At < Until; At = Data.find(": \"", At + 3))
		{
			const size_t End = Data.find('"', At + 3), Close = At - 1, Open = Data.rfind('"', Close - 1);
			const std::string Hers = Data.substr(Open + 1, Close - Open - 1), Senior = Data.substr(At + 3, End - At - 3);
			Check(NavyKin::ShipsOf(Hers) == Senior, Hers + " sails the ships of " + Senior);
			for (const char* Class : { "bb", "ca", "dd", "cv" })
			{
				Check(ShipFineCore::NameFor(Class, Hers, 5 * 64, "", Has) == ShipFineCore::NameFor(Class, Senior, 5 * 64, "", Has), Hers + "'s " + Class + " is one of hers");
			}
			++Kin;
		}
		Check(Kin == 7 && ShipFineCore::NameFor("dd", "CAN", 64, "", Has) == "Destroyer_UK" && ShipFineCore::NameFor("bb", "FFR", 64, "", Has) == "Battleship_FRA", "all seven of them");
		Check(ShipFineCore::NameFor("dd", "SWE", 64, "", Has) == "Destroyer" && ShipFineCore::NameFor("ca", "POL", 64, "", Has) == "Cruiser", "a navy with no ships of its own gets the plain ones");
		// a division is of one class, and both classes are met; Japan's carriers are told apart within one
		std::map<std::string, int> Met, Decks;
		for (int Piece = 1; Piece < 60; ++Piece)
		{
			const std::string First = ShipFineCore::NameFor("bb", "USA", Piece * 64, "", Has);
			++Met[First];
			bool bAlike = true;
			for (int Place = 1; Place < 4; ++Place) bAlike = bAlike && ShipFineCore::NameFor("bb", "USA", Piece * 64 + Place, "", Has) == First;
			Check(bAlike, "one division of battleships is of one class");
			++Decks[ShipFineCore::NameFor("cv", "USA", Piece * 64, "", Has)];
			Check(ShipFineCore::NameFor("cv", "JAP", Piece * 64, "", Has) != ShipFineCore::NameFor("cv", "JAP", Piece * 64 + 1, "", Has), "two Japanese carriers in company are not the same ship");
		}
		Check(Met["Iowa"] > 25 && Met["Arizona"] > 8 && Decks["Essex"] > 15 && Decks["Yorktown"] > 15, "both classes of each are met");
	}

	void Forms()
	{
		using namespace ShipFineCore;
		const Limits By;
		std::vector<Seen> Ships(1);
		Seen& Her = Ships[0];
		Her.bNearReady = true;
		auto At = [&Ships, &Her, &By](double Pixels)
		{
			Her.Pixels = Pixels;
			Choose(Ships, By);
			Her.Now = Her.Want;
			return Her.Want;
		};
		Check(At(100.0) == Form::Far && At(160.0) == Form::Far && At(171.0) == Form::Mid && At(140.0) == Form::Mid && At(134.0) == Form::Far, "far to mid and back, not at one line");
		Check(At(590.0) == Form::Mid && At(601.0) == Form::Near && At(490.0) == Form::Near && At(479.0) == Form::Mid && At(590.0) == Form::Mid, "mid to near and back, not at one line");
		Check(At(5000.0) == Form::Near, "the longest near");
		Her.bNearReady = false;
		Her.Now = Form::Mid;
		Check(At(900.0) == Form::Mid && Her.bFetch, "not near before her mesh is in hand, and it is asked for");
		At(300.0);
		Check(!Her.bFetch, "nor asked for when she is small");
		// a crowd: two near, the longest; the same two while they stay as long as the others
		Ships.assign(5, Seen());
		for (int K = 0; K < 5; ++K)
		{
			Ships[static_cast<size_t>(K)].Key = K;
			Ships[static_cast<size_t>(K)].Pixels = 700.0 + K * 10.0;
			Ships[static_cast<size_t>(K)].bNearReady = true;
			Ships[static_cast<size_t>(K)].Now = Form::Mid;
		}
		Choose(Ships, By);
		Check(Ships[4].Want == Form::Near && Ships[3].Want == Form::Near && Ships[2].Want == Form::Mid && Ships[0].Want == Form::Mid, "two near at once, the longest");
		for (Seen& Each : Ships) Each.Now = Each.Want;
		Ships[0].Pixels = 760.0;
		Choose(Ships, By);
		Check(Ships[4].Want == Form::Near && Ships[3].Want == Form::Near && Ships[0].Want == Form::Mid, "one a little longer does not push another out");
		Ships[0].Pixels = 1500.0;
		Choose(Ships, By);
		Check(Ships[0].Want == Form::Near && Ships[4].Want == Form::Near && Ships[3].Want == Form::Mid, "one far longer does");
		Limits NoneNear;
		NoneNear.NearMost = 0;
		Choose(Ships, NoneNear);
		bool bNone = true;
		for (const Seen& Each : Ships) bNone = bNone && Each.Want == Form::Mid && !Each.bFetch;
		Check(bNone, "none near where none is allowed");
		Check(std::fabs(PixelsLong(250.0, 250.0, 1440.0, 90.0) - 720.0) < 0.5 && PixelsLong(250.0, 0.0, 1440.0, 90.0) < 4000.0, "how long she stands in the picture");
	}

	void Turrets()
	{
		using namespace ShipTurrets;
		// A, B and X as a battleship's: two forward, one aft
		const std::vector<Mount> Guns = { { 0.0, -145.0, 145.0 }, { 0.0, -145.0, 145.0 }, { 180.0, -145.0, 145.0 } };
		Battery B;
		std::vector<Shot> Shots;
		Told In;
		In.T = 10.0;
		Step(B, Guns, In, 4.0, 0.22, Shots);
		Check(B.Turrets.size() == 3 && B.Turrets[0].Off == 0.0 && Shots.empty(), "stowed at first");
		In.bAim = true;
		In.Bearing = 90.0;
		double Before = 0.0, Fastest = 0.0;
		for (int K = 0; K < 900; ++K)
		{
			In.T += 1.0 / 30.0;
			Step(B, Guns, In, 4.0, 0.22, Shots);
			Fastest = std::max(Fastest, std::fabs(B.Turrets[0].Off - Before) * 30.0);
			Before = B.Turrets[0].Off;
			Check(Shots.empty(), "no shot without a salvo");
		}
		Check(Fastest < 4.01 && Fastest > 3.9, "at her own pace");
		Check(std::fabs(B.Turrets[0].Off - 90.0) < 0.01 && std::fabs(B.Turrets[2].Off + 90.0) < 0.01 && B.Turrets[0].bLaid && B.Turrets[2].bLaid, "all three on the beam: the after one the other way about");
		In.FiredAt = In.T;
		std::vector<Shot> All;
		for (int K = 0; K < 60; ++K)
		{
			In.T += 1.0 / 30.0;
			Step(B, Guns, In, 4.0, 0.22, Shots);
			All.insert(All.end(), Shots.begin(), Shots.end());
		}
		Check(All.size() == 3 && All[0].Which == 0 && All[1].Which == 1 && All[2].Which == 2 && std::fabs(All[2].At - All[0].At - 0.44) < 1e-9, "a salvo: each turret once, one after another");
		Check(std::fabs(BackOf(B.Turrets[0], All[0].At + 0.05, 1.6) - 0.5) < 1e-6 && BackOf(B.Turrets[0], All[0].At + 0.15, 1.6) == 1.0 && BackOf(B.Turrets[0], All[0].At + 3.0, 1.6) == 0.0 && BackOf(B.Turrets[0], All[0].At - 1.0, 1.6) == 0.0, "guns back, held and out again");
		double Last = 1.0;
		bool bOut = true;
		for (double S = 0.22; S < 1.82; S += 0.05)
		{
			const double Now = BackOf(B.Turrets[0], All[0].At + S, 1.6);
			bOut = bOut && Now <= Last && Now >= 0.0;
			Last = Now;
		}
		Check(bOut, "running out without a jerk");
		// fine on her bow: the after turret cannot bear, turns as far as it can, holds its fire, and never swings through her
		In.Bearing = 5.0;
		double AftLeast = 1e9;
		for (int K = 0; K < 1800; ++K)
		{
			In.T += 1.0 / 30.0;
			Step(B, Guns, In, 4.0, 0.22, Shots);
			AftLeast = std::min(AftLeast, std::fabs(B.Turrets[2].Off));
		}
		Check(std::fabs(std::fabs(B.Turrets[2].Off) - 145.0) < 0.01 && !B.Turrets[2].bLaid && AftLeast > 80.0, "the after turret at the end of its turn, on the side it was");
		In.FiredAt = In.T;
		All.clear();
		for (int K = 0; K < 60; ++K)
		{
			In.T += 1.0 / 30.0;
			Step(B, Guns, In, 4.0, 0.22, Shots);
			All.insert(All.end(), Shots.begin(), Shots.end());
		}
		Check(All.size() == 2, "and holds its fire");
		// the bearing wavering about dead ahead does not send it from one side to the other
		const double Held = B.Turrets[2].Off;
		bool bHeld = true;
		for (int K = 0; K < 1200; ++K)
		{
			In.T += 1.0 / 30.0;
			In.Bearing = 3.0 * std::sin(K * 0.05);
			Step(B, Guns, In, 4.0, 0.22, Shots);
			bHeld = bHeld && std::fabs(B.Turrets[2].Off - Held) < 1e-6;
		}
		Check(bHeld, "nor does it hunt from side to side");
		// across the bow: a turret goes round by its rest, never past its stops
		In.Bearing = -120.0;
		bool bIn = true;
		for (int K = 0; K < 3000; ++K)
		{
			In.T += 1.0 / 30.0;
			Step(B, Guns, In, 4.0, 0.22, Shots);
			for (size_t G = 0; G < Guns.size(); ++G) bIn = bIn && B.Turrets[G].Off >= Guns[G].Least - 1e-9 && B.Turrets[G].Off <= Guns[G].Most + 1e-9;
		}
		Check(bIn && std::fabs(B.Turrets[0].Off + 120.0) < 0.01 && std::fabs(B.Turrets[2].Off - 60.0) < 0.01, "round by the way that is open to it");
		// fired before any is round: one flash all the same
		In.Bearing = 100.0;
		In.T += 0.03;
		In.FiredAt = In.T;
		Step(B, Guns, In, 4.0, 0.22, Shots);
		Check(Shots.size() == 1, "a salvo before they are round still has a flash");
		// nothing to fire at: home, slowly
		In.bAim = false;
		In.T += 1.0;
		const double Was = B.Turrets[0].Off;
		Step(B, Guns, In, 4.0, 0.22, Shots);
		Check(std::fabs(std::fabs(B.Turrets[0].Off - Was) - 1.2) < 1e-6, "home at a third of the pace");
		// a skip of the clock lays them at once and fires nothing
		In.bAim = true;
		In.Bearing = 40.0;
		In.T += 60.0;
		In.FiredAt = In.T - 5.0;
		Step(B, Guns, In, 4.0, 0.22, Shots);
		Check(std::fabs(B.Turrets[0].Off - 40.0) < 1e-9 && Shots.empty() && BackOf(B.Turrets[0], In.T, 1.6) == 0.0, "a skip lays them at once, and fires nothing");
		In.T += 0.03;
		Step(B, Guns, In, 4.0, 0.22, Shots);
		Check(Shots.empty(), "nor the frame after it");
		In.bAim = false;
		In.T += 60.0;
		Step(B, Guns, In, 4.0, 0.22, Shots);
		Check(B.Turrets[0].Off == 0.0 && B.Turrets[2].Off == 0.0, "and with nothing to fire at, stowed at once");
		Battery Bare;
		Step(Bare, {}, In, 4.0, 0.22, Shots);
		In.FiredAt = In.T + 0.01;
		In.T += 0.02;
		Step(Bare, {}, In, 4.0, 0.22, Shots);
		Check(Shots.empty(), "a ship without turrets fires none");
		// the same whatever the frame rate
		for (const double Rate : { 120.0, 24.0 })
		{
			Battery Each;
			Told Said;
			Said.T = 100.0;
			Step(Each, Guns, Said, 8.0, 0.14, Shots);
			Said.bAim = true;
			Said.Bearing = 77.0;
			for (int K = 1; K <= static_cast<int>(Rate * 5.0); ++K)
			{
				Said.T = 100.0 + K / Rate;
				Step(Each, Guns, Said, 8.0, 0.14, Shots);
			}
			Check(std::fabs(Each.Turrets[0].Off - 40.0) < 1e-6, "as far round in five seconds at any frame rate");
		}
	}
}

int main(int Many, char** Given)
{
	if (Many < 3)
	{
		std::printf("usage: fine_core_test <Source/TheaterCommand> <Content/Models/Ships/Fine>\n");
		return 2;
	}
	Files(Given[2]);
	PaintLists(Given[1]);
	AirDecks(Given[1], Given[2]);
	Corners(Given[1]);
	Names(Given[2]);
	Boats(Given[2]);
	Forms();
	Turrets();
	std::printf("fine ships: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
