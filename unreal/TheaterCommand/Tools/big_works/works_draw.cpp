// Stands the great works with the game's own file (Campaign/CampaignBigWorks.cpp, no engine: see shim/) over a map's
// towns and checks what comes out; with a name and a file it also writes that town's model down, for a picture.
// works_draw towns.txt [Town out.json [wrecked [painted]]]   (towns.txt: towns.py's; for the town "all" they are every town's)
#include "Campaign/CampaignMapActor.h"
#include "Campaign/BigWorks.h"

#include <cstdlib>

namespace
{
	std::vector<std::vector<std::pair<double, double>>> Rings;
	std::vector<int32> RingOf;
	int32 Checks = 0, Faults = 0;
	void Check(bool bHolds, const std::string& What)
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			std::printf("FAULT: %s\n", What.c_str());
		}
	}
}

int32 FCampaignMapData::FindRegionAt(double X, double Y) const
{
	for (size_t R = 0; R < Rings.size(); ++R)
	{
		const auto& Ring = Rings[R];
		bool bIn = false;
		for (size_t I = 0, J = Ring.size() - 1; I < Ring.size(); J = I++)
		{
			if ((Ring[I].second > Y) != (Ring[J].second > Y) && X < (Ring[J].first - Ring[I].first) * (Y - Ring[I].second) / (Ring[J].second - Ring[I].second) + Ring[I].first)
			{
				bIn = !bIn;
			}
		}
		if (bIn)
		{
			return RingOf[R];
		}
	}
	return INDEX_NONE;
}

FVector ACampaignMapActor::ArmySpot(int32 RegionId, int32 Slot, int32, bool*) const
{
	const double Out = RoofsOf.at(RegionId) + 8.0;
	const FVector2D At = Data.Regions[RegionId].Center + FVector2D(Slot == 0 ? 0.34 * Out : -0.34 * Out, -0.94 * Out);
	return SurfacePoint(At.X, At.Y, 0.0);
}

int main(int Count, char** Words)
{
	std::FILE* In = Count > 1 ? std::fopen(Words[1], "r") : nullptr;
	if (!In)
	{
		return 2;
	}
	ACampaignMapActor Table;
	static char Line[1 << 20];
	int32 From = -1; // (the whole world's map goes on from Europe's: its provinces are counted from its own first)
	while (std::fgets(Line, sizeof Line, In))
	{
		char* At = Line + 1;
		if (Line[0] == 'T')
		{
			FCampaignRegion Region;
			Region.Id = static_cast<int32>(std::strtol(At, &At, 10));
			From = From < 0 ? Region.Id : From;
			Region.Id -= From;
			Region.Factories = static_cast<int32>(std::strtol(At, &At, 10));
			Region.Center.X = std::strtod(At, &At);
			Region.Center.Y = std::strtod(At, &At);
			Table.RoofsOf[Region.Id] = std::strtod(At, &At);
			Region.Name = std::string(At + 1, std::strcspn(At + 1, "\n"));
			if (Region.Id != Table.Data.Regions.Num())
			{
				std::printf("the provinces are not in their order\n");
				return 2;
			}
			Table.Data.Regions.Add(Region);
		}
		else if (Line[0] == 'R')
		{
			RingOf.push_back(static_cast<int32>(std::strtol(At, &At, 10)) - From);
			Rings.emplace_back();
			for (char* Next = nullptr;; At = Next)
			{
				const double X = std::strtod(At, &Next);
				if (Next == At)
				{
					break;
				}
				At = Next;
				Rings.back().emplace_back(X, std::strtod(At, &Next));
			}
		}
	}
	std::fclose(In);
	Table.Roll = 0.35;
	auto Find = [&Table](const char* Name) { for (const FCampaignRegion& Region : Table.Data.Regions) { if (Region.Name == Name) { return Region.Id; } } return -1; };
	auto Whole = [&Table](const std::string& When)
	{
		const FMiniatureMesh& Laid = Table.WorksStand.Laid;
		bool bCorners = true, bFaces = true, bWell = Laid.Vertices.Num() == Laid.Normals.Num() && Laid.Vertices.Num() == Laid.Colors.Num() && Laid.Triangles.Num() % 3 == 0;
		for (int32 K = 0; K + 2 < Laid.Triangles.Num(); K += 3)
		{
			const int32 A = Laid.Triangles[K], B = Laid.Triangles[K + 1], C = Laid.Triangles[K + 2];
			if (!Laid.Vertices.IsValidIndex(A) || !Laid.Vertices.IsValidIndex(B) || !Laid.Vertices.IsValidIndex(C))
			{
				bCorners = false;
				break;
			}
			// (the engine draws the side from which the corners run clockwise: left-handed, so the cross product points away from it)
			const FVector Out = FVector::CrossProduct(Laid.Vertices[B] - Laid.Vertices[A], Laid.Vertices[C] - Laid.Vertices[A]);
			bFaces &= FVector::DotProduct(Out, Laid.Normals[A]) <= 1.0e-6;
		}
		Check(bWell && bCorners, When + ": a corner points at no point");
		Check(bFaces, When + ": a face is seen from behind");
	};
	// ---- The first look: every yard is seated, the towns are built once more for those among roofs.
	Check(Table.TendBigWorks(), "the yards were not seated");
	Whole("all standing");
	int32 Halls = 0, Without = 0;
	for (const FCampaignRegion& Region : Table.Data.Regions)
	{
		const auto* Yard = Table.BigWorksYards.Find(Region.Id);
		Check((Region.Factories > 0) == (Yard != nullptr), Region.Name + " has a yard and no factory, or the other way about");
		Halls += Yard && Yard->bStands ? TheaterBigWorks::Shown(Region.Factories) : 0;
		Without += Yard && !Yard->bStands;
	}
	Check(Table.BigWorksStacks.Num() == Halls, "a stack for each hall");
	Check(Table.TownsBuilt <= 1, "the towns were built more than once");
	std::printf("%d halls, %d towns without ground, %d points, the towns built again %d time(s)\n", Halls, Without, Table.WorksStand.Laid.Vertices.Num(), Table.TownsBuilt);
	// ---- Nothing changed: nothing is done.
	const int32 StoodOnce = Table.WorksStand.Stood, BuiltOnce = Table.TownsBuilt;
	Check(!Table.TendBigWorks() && Table.WorksStand.Stood == StoodOnce && Table.TownsBuilt == BuiltOnce, "the works were stood again for nothing");
	// ---- A wreck told: the halls are stood again, the towns are not, and a stack is gone.
	int32 First = 0;
	while (Table.Data.Regions[First].Factories < 2 || !Table.BigWorksYards[First].bStands)
	{
		++First;
	}
	Table.WreckedIn.Add(First, 1);
	Check(!Table.TendBigWorks() && Table.WorksStand.Stood == StoodOnce + 1 && Table.TownsBuilt == BuiltOnce && Table.BigWorksStacks.Num() == Halls - 1, "one wreck told");
	Whole("with a wreck");
	Table.WreckedIn.Reset();
	// ---- A factory more beside one: it stands in the room kept for it, and the yard does not move.
	int32 Single = 0;
	while (Table.Data.Regions[Single].Factories != 1)
	{
		++Single;
	}
	const FVector2D Stood = Table.BigWorksYards[Single].Middle;
	Table.LastWorks.SetNum(Table.Data.Regions.Num());
	Table.LastWorks[Single].X = 1;
	Check(!Table.TendBigWorks() && Table.BigWorksYards[Single].Middle == Stood && Table.BigWorksStacks.Num() == Halls + 1, "a second factory beside one");
	Table.LastWorks[Single].X = 2;
	Check(Table.TendBigWorks() && Table.BigWorksYards[Single].PlannedFor == 3 && Table.BigWorksStacks.Num() == Halls + 2, "a third outgrows the yard");
	// ---- One sent away by train: the rules' own list says so.
	TMap<int32, int32> Told;
	Told.Add(Single, 0);
	Table.ShowFactories(Told);
	Check(Table.bBigWorksStale && !Table.TendBigWorks() && Table.BigWorksStacks.Num() == Halls - 1, "a town whose factories went by train");
	Whole("after the train");
	// ---- In the towns' paint (tc.Map.TrueTowns): the same halls, every point of them on the sheet.
	{
		const FMiniatureMesh Plain = Table.WorksStand.Laid;
		UMaterialInterface Painted;
		Table.TownMaterial = &Painted;
		Table.BigWorksStood = 0;
		Table.WreckedIn.Add(First, 1);
		Table.TendBigWorks();
		Whole("painted");
		Table.WreckedIn.Reset();
		Table.TendBigWorks();
		Whole("painted, the wreck mended");
		const FMiniatureMesh& Laid = Table.WorksStand.Laid;
		bool bSame = Laid.Vertices.Num() == Plain.Vertices.Num() && Laid.Triangles.Num() == Plain.Triangles.Num(), bOnSheet = Laid.Trim.Num() == Laid.Vertices.Num();
		for (int32 K = 0; bSame && K < Laid.Vertices.Num(); ++K) { bSame = (Laid.Vertices[K] - Plain.Vertices[K]).Size() < 1.0e-9; }
		for (int32 K = 0; bOnSheet && K < Laid.Trim.Num(); ++K) { bOnSheet = std::isfinite(Laid.Trim[K].X) && Laid.Trim[K].Y >= 0.0 && Laid.Trim[K].Y <= 1.0; }
		Check(Plain.Trim.Num() == 0, "plain halls wear paint");
		Check(bSame, "painted halls are not the plain ones");
		Check(bOnSheet, "a point of a painted hall is off the sheet");
		Table.TownMaterial = nullptr;
		Table.BigWorksStood = 0;
		Table.TendBigWorks();
	}
	if (Count > 3)
	{
		const bool bAll = std::strcmp(Words[2], "all") == 0;
		const int32 Id = bAll ? 0 : Find(Words[2]);
		if (Id < 0)
		{
			std::printf("no town %s\n", Words[2]);
			return 2;
		}
		ACampaignMapActor Alone = Table;
		Alone.TownMesh = &Alone.TownsStand;
		Alone.BigWorksMesh = &Alone.WorksStand;
		Alone.FactoriesTold.Reset();
		Alone.LastWorks.Reset();
		Alone.Roll = 0.0;
		for (FCampaignRegion& Region : Alone.Data.Regions)
		{
			Region.Factories = bAll || Region.Id == Id ? Region.Factories : 0;
		}
		Alone.WreckedIn.Add(Id, Count > 4 ? std::atoi(Words[4]) : 0);
		Alone.bBigWorksStale = true;
		UMaterialInterface Painted;
		Alone.TownMaterial = Count > 5 ? &Painted : nullptr; // (in the towns' paint: "on" then says where on their sheet each point lies)
		Alone.TendBigWorks();
		const FMiniatureMesh& Laid = Alone.WorksStand.Laid;
		const FVector2D Town = Alone.Data.Regions[Id].Center;
		std::FILE* Out = std::fopen(Words[3], "w");
		std::fprintf(Out, "{\"town\":[%.2f,%.2f],\"roofs\":%.2f,\"at\":[", -Town.Y * 10.0, Town.X * 10.0, Alone.RoofsOf[Id]);
		for (int32 K = 0; K < Laid.Vertices.Num(); ++K)
		{
			std::fprintf(Out, "%s%.2f,%.2f,%.2f", K ? "," : "", Laid.Vertices[K].X, Laid.Vertices[K].Y, Laid.Vertices[K].Z);
		}
		std::fprintf(Out, "],\"facing\":[");
		for (int32 K = 0; K < Laid.Normals.Num(); ++K)
		{
			std::fprintf(Out, "%s%.3f,%.3f,%.3f", K ? "," : "", Laid.Normals[K].X, Laid.Normals[K].Y, Laid.Normals[K].Z);
		}
		std::fprintf(Out, "],\"ink\":[");
		for (int32 K = 0; K < Laid.Colors.Num(); ++K)
		{
			std::fprintf(Out, "%s%d,%d,%d", K ? "," : "", Laid.Colors[K].R, Laid.Colors[K].G, Laid.Colors[K].B);
		}
		std::fprintf(Out, "],\"on\":[");
		for (int32 K = 0; K < Laid.Trim.Num(); ++K)
		{
			std::fprintf(Out, "%s%.5f,%.5f", K ? "," : "", Laid.Trim[K].X, Laid.Trim[K].Y);
		}
		std::fprintf(Out, "],\"corners\":[");
		for (int32 K = 0; K < Laid.Triangles.Num(); ++K)
		{
			std::fprintf(Out, "%s%d", K ? "," : "", Laid.Triangles[K]);
		}
		std::fprintf(Out, "],\"stacks\":[");
		for (int32 K = 0; K < Alone.BigWorksStacks.Num(); ++K)
		{
			const auto& Stack = Alone.BigWorksStacks[K];
			std::fprintf(Out, "%s[%.2f,%.2f,%.2f,%.3f,%d,%d]", K ? "," : "", Stack.Top.X, Stack.Top.Y, Stack.Top.Z, Stack.Size, Stack.Of, Stack.bMiddle ? 1 : 0);
		}
		std::fprintf(Out, "],\"smoke\":[");
		for (int32 K = 0; K < 50; ++K)
		{
			const TheaterBigWorks::FPuff Puff = TheaterBigWorks::PuffAt(K / 50.0, false);
			std::fprintf(Out, "%s[%.3f,%.3f,%.3f,%.3f,%.3f]", K ? "," : "", Puff.Up, Puff.Lee, Puff.Out, Puff.Thick, Puff.Paled);
		}
		std::fprintf(Out, "]}\n");
		std::fclose(Out);
	}
	std::printf("%d checks, %d faults\n", Checks, Faults);
	return Faults ? 1 : 0;
}
