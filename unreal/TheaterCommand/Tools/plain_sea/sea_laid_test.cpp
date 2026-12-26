// The game's own sea (AAirStage::BuildSea, DressSea and what they stand on, cut out of Battle/AirStage.cpp by sea_cut.py), laid and
// dressed on stand-ins for the engine (tc.Speed.PlainSea):
//   - laid in blocks it is the same water as in one sheet: the grid's triangles, each once, with the same corners, colours, slopes
//     and places on the shore's picture, and the plain water round it flat, of one colour, and placed on that picture alike;
//   - with the switch at 0 every sheet has the whole paint, at 1 the near form, at 2 a block has the far form only where no ray of the
//     picture meets it before the whitecaps' own fade is over, by the numbers of the paint it wears; turned at any moment;
//   - the plainer paints have every number the whole one has, also those told after they were made;
//   - a fleet action's sea stays one sheet and takes its own form; a still sea, or a Mac without the new paints, keeps what it has;
//   - a sheet is given an ink only where it has another: a still eye costs nothing.
// It says what it held, and ends with 1 where something did not hold.
#include "sea_stand_in.h"

#include "Battle/PlainSea.h"

#include <array>
#include <random>
#include <set>

namespace StageParts
{
	/** (a colour by its six letters, which the borrowed stand-in lacks) */
	struct FHexed : FColor
	{
		using FColor::FColor;
		FHexed(const FColor& From) : FColor(From) {}
		static FColor FromHex(const char* Hex)
		{
			unsigned Is = 0;
			std::sscanf(Hex, "%x", &Is);
			return FColor(static_cast<uint8>(Is >> 16), static_cast<uint8>(Is >> 8), static_cast<uint8>(Is));
		}
	};
#define FColor FHexed
#include "sea_parts.inc"
#undef FColor
}

class AAirStage
{
public:
#include "sea_members.inc"
	FTransform Place;
	const FTransform& GetActorTransform() const { return Place; }
	FVector GetActorScale3D() const { return FVector(Place.Size, Place.Size, Place.Size); }
	double UnitsPerMetre = 1.0, SunElevation = 25.0, StageTurn = 0.0;
	FVector2D StageAim, BoardTarget;
	double ShoreWest = -1.0, ShoreSouth = -1.0, ShoreSpan = 2.0;
	double SeaDownwind = 250.0, SeaWind = 0.0, SeaPatchTilt = 60.0;
	FBattleEffects* Effects = nullptr;
	USceneComponent* Root = nullptr;
	TArray<TObjectPtr<UTheaterStillMesh>> StillMeshes;
	TObjectPtr<UTexture2D> SeaShore;
	void Down()
	{
		for (TObjectPtr<UTheaterStillMesh>& Mesh : StillMeshes) Mesh->bGone = true;
		StillMeshes.Reset();
	}
};
#include "sea_bodies.inc"

namespace
{
	int Checks = 0, Failed = 0;
	void Check(bool bHeld, const char* What)
	{
		++Checks;
		if (!bHeld)
		{
			++Failed;
			std::printf("FAILED: %s\n", What);
		}
	}
	std::mt19937_64 Dice(1942);
	double From(double A, double B) { return std::uniform_real_distribution<double>(A, B)(Dice); }

	void Paints(bool bPlainToo)
	{
		PaintsMade.clear();
		std::vector<std::string> Names{ "M_StageSea", "M_MapSurface" };
		if (bPlainToo) for (const char* Name : { "M_PlainSeaAir", "M_PlainSeaAirFar", "M_PlainSeaAirOpen", "M_PlainSeaAirOpenFar", "M_PlainSeaFleet" }) Names.push_back(Name);
		for (const std::string& Name : Names)
		{
			auto One = std::make_unique<UMaterialInterface>();
			One->Name = Name;
			PaintsMade["/Game/Campaign/Materials/" + Name + "." + Name] = std::move(One);
		}
	}

	UTexture2D Shore, OnePoint, Lace;
	/** A stage of an air battle or a fleet action, its sea told what the game tells it. */
	void Set(AAirStage& Stage, bool bFleet, bool bLand, const char* Paint = "M_StageSea")
	{
		Shore.Side = 512;
		OnePoint.Side = 1;
		Stage.Down();
		Stage.UnitsPerMetre = Dice() % 2 ? 1.0 : 100.0;
		Stage.Place.At = FVector(From(-5e4, 5e4), From(-5e4, 5e4), 0.0);
		Stage.Place.Yaw = From(-3.0, 3.0);
		Stage.Place.Size = Dice() % 2 ? 1.0 : 0.25;
		Stage.StageTurn = From(-3.0, 3.0);
		Stage.StageAim = FVector2D(From(-9e3, 9e3), From(-9e3, 9e3));
		Stage.BoardTarget = FVector2D(From(-4e4, 4e4), From(-4e4, 4e4));
		Stage.SunElevation = From(10.0, 60.0);
		Stage.ShoreWest = -30000.0;
		Stage.ShoreSouth = -28000.0;
		Stage.ShoreSpan = 61000.0;
		Stage.SeaInk = UMaterialInstanceDynamic::Create(PaintsMade["/Game/Campaign/Materials/" + std::string(Paint) + "." + Paint].get(), nullptr);
		Stage.SeaShore = bLand ? &Shore : &OnePoint;
		const double Metre = Stage.UnitsPerMetre * Stage.Place.Size;
		auto Tell = [&Stage](const char* Name, double To) { Stage.SeaInk->SetScalarParameterValue(Name, static_cast<float>(To)); };
		Tell("FoamNear", 400.0 * Metre);
		Tell("FoamSpan", 1100.0 * Metre);
		Tell("FoamFadeFrom", (bFleet ? 1800.0 : From(2000.0, 6000.0)) * Metre);
		Tell("FoamFadeSpan", (bFleet ? 2500.0 : From(2000.0, 7000.0)) * Metre);
		Tell("LaceUnits", 1.0);
		if (bFleet) Tell("SkyReflect", 1.0);
	}

	using Corner = std::array<double, 11>;
	Corner Of(const FProcMeshVertex& V) { return { V.Position.X, V.Position.Y, V.Position.Z, V.Normal.X, V.Normal.Y, V.Normal.Z, V.UV0.X, V.UV0.Y, double(V.Color.R), double(V.Color.G), double(V.Color.B) }; }
	using Three = std::array<Corner, 3>;
	/** Every triangle of the sea, the grid's and the plain water's apart (a triangle more than 300 m a side is plain water). */
	void Gather(const AAirStage& Stage, std::multiset<Three>& Grid, std::vector<Three>& Plain)
	{
		for (int32 K = 0; K < Stage.SeaSheets.Num(); ++K)
		{
			const FProcMeshSection& Section = Stage.SeaSheets[K].Mesh.Get()->ProcMeshSections[0];
			for (std::size_t T = 0; T + 2 < Section.ProcIndexBuffer.size(); T += 3)
			{
				const Three One{ Of(Section.ProcVertexBuffer[Section.ProcIndexBuffer[T]]), Of(Section.ProcVertexBuffer[Section.ProcIndexBuffer[T + 1]]), Of(Section.ProcVertexBuffer[Section.ProcIndexBuffer[T + 2]]) };
				double Long = 0.0;
				for (int A = 0; A < 3; ++A) Long = std::max(Long, std::hypot(One[A][0] - One[(A + 1) % 3][0], One[A][1] - One[(A + 1) % 3][1]));
				if (Long < 400.0 * Stage.UnitsPerMetre) Grid.insert(One); else Plain.push_back(One);
			}
		}
	}
	double Turn(const Three& T) { return (T[1][0] - T[0][0]) * (T[2][1] - T[0][1]) - (T[1][1] - T[0][1]) * (T[2][0] - T[0][0]); }

	void Laid()
	{
		for (int Go = 0; Go < 4; ++Go)
		{
			AAirStage Stage;
			Set(Stage, false, Go % 2 == 0);
			TheaterSpeed::Switch = Go < 2 ? 0 : 1;
			Stage.BuildSea();
			std::multiset<Three> Whole, Blocks;
			std::vector<Three> WholePlain, BlocksPlain;
			Gather(Stage, Whole, WholePlain);
			Check(Stage.SeaSheets.Num() == 1 && Stage.StillMeshes.Num() == 1 && !Stage.bSeaInBlocks, "with the switch under 2 the sea is one sheet");
			Stage.Down();
			TheaterSpeed::Switch = 2;
			Stage.BuildSea();
			Gather(Stage, Blocks, BlocksPlain);
			Check(Stage.SeaSheets.Num() == 196 && Stage.StillMeshes.Num() == 196, "with it at 2 an air battle's is 196 blocks");
			Check(Whole.size() == 2u * 192u * 192u && Whole == Blocks, "the same triangles of the grid, corner for corner");
			double Area[2] = { 0.0, 0.0 }, Off = 0.0;
			bool bUp = true, bAlike = true;
			const double U = Stage.UnitsPerMetre;
			for (int Way = 0; Way < 2; ++Way)
			{
				for (const Three& One : Way ? BlocksPlain : WholePlain)
				{
					Area[Way] += 0.5 * std::abs(Turn(One)) / (U * U);
					bUp = bUp && Turn(One) * Turn(*Whole.begin()) > 0.0;
					for (const Corner& C : One)
					{
						bAlike = bAlike && C[2] == 0.0 && C[3] == 0.0 && C[4] == 0.0 && C[5] == 1.0 && C[8] == WholePlain[0][0][8] && C[9] == WholePlain[0][0][9] && C[10] == WholePlain[0][0][10];
						const FVector2D On = Stage.BoardToStage(FVector2D(C[1], C[0]) / U), Falls = Stage.ShoreAt(On.X, On.Y);
						Off = std::max(Off, std::max(std::abs(Falls.X - C[6]), std::abs(Falls.Y - C[7])));
					}
				}
			}
			Check(BlocksPlain.size() == 104 && WholePlain.size() == 8 && std::abs(Area[0] - Area[1]) < 1e-6 * Area[0], "as much plain water round it");
			Check(bUp && bAlike && Off < 1e-9, "the plain water flat, of one colour, facing up, and placed on the shore's picture as the grid is");
		}
	}

	std::string Wears(const AAirStage& Stage, int32 K)
	{
		auto* Ink = static_cast<UMaterialInstanceDynamic*>(Stage.SeaSheets[K].Mesh.Get()->GetMaterial(0));
		return Ink->Parent->Name;
	}

	void Dressed(bool bLand)
	{
		const std::string Near = bLand ? "M_PlainSeaAir" : "M_PlainSeaAirOpen", Beyond = Near + "Far";
		long long Water = 0, OnFar = 0;
		int Wrong = 0, Misdressed = 0, Untold = 0, Frames = 0, Turned = 0;
		for (int Battle = 0; Battle < 6; ++Battle)
		{
			AAirStage Stage;
			Set(Stage, false, bLand);
			TheaterSpeed::Switch = 2;
			Stage.BuildSea();
			UTheaterStillMesh Shallow;
			Shallow.SetMaterial(0, Stage.SeaInk);
			Stage.SeaShallows.Add(TWeakObjectPtr<UTheaterStillMesh>(&Shallow));
			const double Metre = Stage.UnitsPerMetre * Stage.Place.Size;
			// (an eye that flies about the battle, comes down and goes up, cuts now and then; and the switch turned under way)
			FVector Eye(From(-2e4, 2e4), From(-2e4, 2e4), From(50.0, 6000.0)), Goes(From(-90.0, 90.0), From(-90.0, 90.0), From(-20.0, 20.0));
			for (int Frame = 0; Frame < 400; ++Frame, ++Frames)
			{
				if (Frame % 97 == 96) Eye = FVector(From(-3e4, 3e4), From(-3e4, 3e4), From(5.0, 7000.0));
				Eye = Eye + Goes;
				Eye.Z = std::max(Eye.Z, 3.0);
				const int32 Was = TheaterSpeed::Switch;
				if (Frame % 61 == 60) TheaterSpeed::Switch = static_cast<int32>(Dice() % 3);
				Turned += TheaterSpeed::Switch != Was;
				if (Frame == 150) Stage.TearCaps(&Lace);
				const double Lens = From(20.0, 80.0), Aspect = From(1.2, 2.4), Yaw = From(-3.14, 3.14), Pitch = From(-0.9, 0.1);
				const FVector EyeAt = Stage.GetActorTransform().TransformPosition(Stage.SeaMiddle + Eye * Stage.UnitsPerMetre);
				Stage.SeaSeenFrom(EyeAt, Lens, Aspect);
				for (int32 K = 0; K < Stage.SeaSheets.Num(); ++K)
				{
					const std::string Has = Wears(Stage, K);
					Misdressed += TheaterSpeed::Switch == 0 ? Has != "M_StageSea" : TheaterSpeed::Switch == 1 ? Has != Near : Has != Near && Has != Beyond;
				}
				Misdressed += static_cast<UMaterialInstanceDynamic*>(Shallow.GetMaterial(0))->Parent->Name != (TheaterSpeed::Switch == 0 ? std::string("M_StageSea") : Near);
				if (TheaterSpeed::Switch > 0)
				{
					for (UMaterialInstanceDynamic* Ink : { Stage.SeaPlainInk.Get(), Stage.SeaPlainFarInk.Get() })
					{
						Untold += !(Ink->Scalars == Stage.SeaInk->Scalars && Ink->Textures == Stage.SeaInk->Textures && Ink->Vectors == Stage.SeaInk->Vectors);
					}
				}
				if (TheaterSpeed::Switch < 2) continue;
				// (rays through the picture, in the world, against the paint the block they meet wears)
				const double Half = std::tan(FMath::DegreesToRadians(Lens * 0.5));
				const FVector Ahead(std::cos(Pitch) * std::cos(Yaw), std::cos(Pitch) * std::sin(Yaw), std::sin(Pitch)), Right(-std::sin(Yaw), std::cos(Yaw), 0.0),
					Up(-std::sin(Pitch) * std::cos(Yaw), -std::sin(Pitch) * std::sin(Yaw), std::cos(Pitch));
				for (int Ray = 0; Ray < 60; ++Ray)
				{
					const FVector Along = Ahead + Right * (From(-1.0, 1.0) * Half) + Up * (From(-1.0, 1.0) * Half / Aspect);
					if (Along.Z > -1e-6) continue;
					const double Depth = (EyeAt.Z - Stage.Place.At.Z) / -Along.Z; // (world units, as the paint's own depth)
					const FVector Meets = Stage.GetActorTransform().InverseTransformPosition(EyeAt + Along * Depth) - Stage.SeaMiddle;
					for (int32 K = 0; K < Stage.SeaSheets.Num(); ++K)
					{
						const PlainSea::Piece& Lies = Stage.SeaSheets[K].Lies;
						const double X = Meets.X / Stage.UnitsPerMetre, Y = Meets.Y / Stage.UnitsPerMetre;
						if (X < Lies.West || X > Lies.East || Y < Lies.South || Y > Lies.North) continue;
						++Water;
						if (Wears(Stage, K) != Beyond) continue;
						++OnFar;
						const UMaterialInstanceDynamic* Ink = Stage.SeaPlainFarInk;
						Wrong += Depth < static_cast<double>(Ink->K2_GetScalarParameterValue("FoamFadeFrom")) + Ink->K2_GetScalarParameterValue("FoamFadeSpan");
					}
				}
				(void)Metre;
			}
			// (a still eye: nothing is given a new ink, and nothing copied again)
			TheaterSpeed::Switch = 2;
			Stage.SeaSeenFrom(FVector(0.0, 0.0, 4100.0), 55.0, 1.6);
			for (int32 K = 0; K < Stage.SeaSheets.Num(); ++K) Stage.SeaSheets[K].Mesh.Get()->Tally();
			const int Copied = Stage.SeaPlainInk->Copied;
			for (int Frame = 0; Frame < 50; ++Frame) Stage.SeaSeenFrom(FVector(0.0, 0.0, 4100.0), 55.0, 1.6);
			int Given = 0;
			for (int32 K = 0; K < Stage.SeaSheets.Num(); ++K) Given += Stage.SeaSheets[K].Mesh.Get()->MaterialsSet;
			Check(Given == 0 && Stage.SeaPlainInk->Copied == Copied, "a still eye costs no sheet a new ink");
			Stage.ShowSea(false);
			int Seen = 0;
			for (int32 K = 0; K < Stage.SeaSheets.Num(); ++K) Seen += Stage.SeaSheets[K].Mesh.Get()->IsVisible();
			Check(Seen == 0, "the sea hidden is hidden whole");
			Stage.Down();
		}
		Check(Water > 20000 && OnFar > 2000 && Turned > 10, "enough water met, and the switch turned often enough, to tell");
		Check(Wrong == 0, "no ray meets a block without whitecaps before their fade is over");
		Check(Misdressed == 0, "each sheet, and the shallows, in the paint the switch asks for");
		Check(Untold == 0, "the plainer paints have every number of the whole one, also those told later");
		std::printf("%s: %d pictures, %lld rays on water, %lld on the far paint, the switch turned %d times\n", bLand ? "land in the stage" : "open sea", Frames, Water, OnFar, Turned);
	}

	void Others()
	{
		{
			AAirStage Stage;
			Set(Stage, true, false);
			TheaterSpeed::Switch = 2;
			Stage.BuildSea();
			Check(Stage.SeaSheets.Num() == 1, "a fleet action's sea is one sheet with the switch at 2 too");
			Stage.DressSea();
			Check(Wears(Stage, 0) == "M_PlainSeaFleet", "and has its own form");
			TheaterSpeed::Switch = 0;
			Stage.DressSea();
			Check(Wears(Stage, 0) == "M_StageSea", "and the whole paint again with the switch at 0");
		}
		{
			AAirStage Stage;
			Set(Stage, true, true); // (none in the game: it mirrors the sky and has a shore)
			TheaterSpeed::Switch = 1;
			Stage.BuildSea();
			Stage.DressSea();
			Check(Wears(Stage, 0) == "M_StageSea", "a sea no form fits keeps the whole paint");
		}
		{
			AAirStage Stage;
			Set(Stage, false, true, "M_MapSurface");
			TheaterSpeed::Switch = 2;
			Stage.BuildSea();
			Stage.SeaSeenFrom(FVector(0.0, 0.0, 4000.0), 55.0, 1.6);
			Check(Stage.SeaSheets.Num() == 1 && Wears(Stage, 0) == "M_MapSurface", "a still sea stays as it is");
		}
		{
			Paints(false);
			AAirStage Stage;
			Set(Stage, false, true);
			TheaterSpeed::Switch = 2;
			Stage.BuildSea();
			const std::size_t Said = MarksShim::Logged.size();
			Stage.SeaSeenFrom(FVector(0.0, 0.0, 4000.0), 55.0, 1.6);
			Stage.SeaSeenFrom(FVector(0.0, 0.0, 4000.0), 55.0, 1.6);
			int Whole = 0;
			for (int32 K = 0; K < Stage.SeaSheets.Num(); ++K) Whole += Wears(Stage, K) == "M_StageSea";
			Check(Whole == Stage.SeaSheets.Num(), "a Mac without the new paints keeps the whole one");
			Check(MarksShim::Logged.size() == Said + 3 && MarksShim::Logged[Said].find("build_content.sh") != std::string::npos, "and the log says so, once");
			Paints(true);
		}
		{
			AAirStage Stage;
			Set(Stage, false, true);
			TheaterSpeed::Switch = 0;
			Stage.BuildSea();
			const std::size_t Said = MarksShim::Logged.size();
			Stage.SeaSeenFrom(FVector(0.0, 0.0, 4000.0), 55.0, 1.6);
			Check(!Stage.SeaPlainInk && MarksShim::Logged.size() == Said && Wears(Stage, 0) == "M_StageSea", "with the switch at 0 nothing is made and nothing said");
		}
	}
}

int main()
{
	Paints(true);
	Laid();
	Dressed(true);
	Dressed(false);
	Others();
	std::printf("plain_sea laid: %d checks, %d failed\n", Checks, Failed);
	return Failed ? 1 : 0;
}
