// Raids over the game's own map, flown by the game's own code: how one is sent out (ACampaignMapActor::FlySortie), flown
// (UpdateSorties, FlyTrueRaid), shot at (FireAtTrueRaid, RaidGunfire), drawn (DrawTrueRaids) and taken off the table
// (EndTrueRaid), compiled against the stand-ins of Tools/true_armies. From every country's towns to towns of its
// neighbours, one flight and four, by day and by night, met and not, over land and over sea. In every frame: every machine
// has a place over the ground that the table has, no more than two models are made, all that is drawn is somewhere and of
// some size; by night no more than eight lamps are lit, over the ground and by something that burns, and none by day
// (LightTrueRaids); and a raid that is over leaves nothing behind but its fires, and those go out, their lamps with them.
// Usage: raid_test [-Raids=60] [-Seed=1] [-TheaterWorld] [-Old] (-Old: with the switch off, the three great bombers as they were)
#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignRaids.h"
#include "Campaign/CampaignSounds.h"
#include "Campaign/MapRaidNight.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

// (What the raids call and this test only counts.)
static int Heard = 0;
void CampaignSounds::Play(const UObject*, const TCHAR*, float, float) { ++Heard; }
void CampaignSounds::PlayLater(const UObject*, const TCHAR*, float, float) { ++Heard; }
bool ACampaignMapActor::TakeBillows() { return true; }
static int Smoked = 0;
void ACampaignMapActor::AddBattleSmoke(int32) { ++Smoked; }

namespace
{
	int64 Checks = 0, Faults = 0;
	std::map<std::string, int32> Said;

	void Check(bool bHolds, const char* Fault, const std::string& Where = std::string())
	{
		++Checks;
		if (!bHolds)
		{
			++Faults;
			if (Said[Fault]++ < 4) { std::printf("  FAULT: %s: %s\n", Fault, Where.c_str()); }
		}
	}
	double Asked(const char* Name, double Else)
	{
		FString Value;
		return FParse::Value(FCommandLine::Get(), Name, Value) ? std::atof(*Value) : Else;
	}
	bool Whole(const FVector& A) { return std::isfinite(A.X) && std::isfinite(A.Y) && std::isfinite(A.Z); }

	/** What is drawn in one frame, counted, with each of its numbers looked at. */
	struct FDrawn
	{
		int32 Lumps = 0, Tongues = 0, Blazes = 0, Fumes = 0, Lights = 0, Shades = 0, Streaks = 0, Heaps = 0;
	};
}

int main(int Words, char** Word)
{
	for (int K = 1; K < Words; ++K) { GCommandLine += std::string(Word[K]) + " "; }
	const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("Old"));
	if (!bOld) { GCommandLine += "-TheaterTrueRaid "; }
	ConsoleByName()["tc.Look.NightRaid"](1.0); // (or no raid is flown by night)
	GProjectDir = PROJECT;
	GContentDir = PROJECT "Content/";
	static UMaterialInstanceDynamic Paint;
	ACampaignMapActor* Map = new ACampaignMapActor;
	UWorld* World = Map->W = new UWorld;
	World->Viewer = new APlayerController;
	World->Viewer->PlayerCameraManager = new APlayerCameraManager;
	FString Error;
	if (!Map->Data.Load(Error))
	{
		std::printf("the map does not load: %s\n", *Error);
		return 2;
	}
	const FCampaignMapData& Data = Map->Data;
	Map->Terrain.Build(Data);
	if (Data.bWorld) { Map->WorldTerrain.BuildOver(Data, Data.WorldMinX, Data.WorldMinY, Data.WorldWidth, Data.WorldHeight, 6.0, true); }
	Map->PieceMaterial = &Paint;
	Map->BeamMaterial = &Paint;
	Map->HighlightMaterial = &Paint;
	Map->Root = NewObject<USceneComponent>(Map);
	Map->SortieMesh = NewObject<UProceduralMeshComponent>(Map);
	Map->BeamMesh = NewObject<UProceduralMeshComponent>(Map);
	Map->RaidLightMesh = NewObject<UProceduralMeshComponent>(Map);
	auto Parts = [&]()
	{
		int32 Many = 0;
		for (const UActorComponent* Part : Map->Comps) { Many += Part->bGone ? 0 : 1; }
		return Many - Map->RaidLamps.Num(); // (its lamps are kept from raid to raid)
	};
	const int32 Bare = Parts();

	FRandomStream Luck(static_cast<int32>(Asked("Seed=", 1.0)));
	const int32 Raids = static_cast<int32>(Asked("Raids=", 60.0));
	const double U = Map->UnitScale;
	World->Now = 100.0;
	std::vector<double> Legs;
	double MostLumps = 0.0, MostMachines = 0.0, Machines = 0.0, Frames = 0.0, SumLumps = 0.0, Points = 0.0, MostModels = 0.0;
	std::map<std::string, int32> Flew;
	double MostRounds = 0.0, SumLamps = 0.0, NightFrames = 0.0, Brightest = 0.0;
	int64 LampsBy[TheaterMapRaid::MostLamps + 1] = {}, BeamsLit = 0;
	int32 Stood = 0, Night = 0, Fell = 0, Fires = 0, Splashes = 0, Struck = 0, Meeters = 0;
	double FarStart = 0.0, FarLand = 0.0;
	// (two provinces in three have an airfield, each beside its town as the towns of a war have them, and every one has its holder)
	for (int32 Id = 0; Id < Data.Regions.Num(); ++Id)
	{
		Map->CampHolders.Add(Data.Regions[Id].Owner);
		if (Id % 3 != 0) { Map->AirfieldLie.Add(Id, FVector2D(Id * 37 % 360, 1 + Id % 4)); }
		if (Id % 3 != 0) { Map->AirfieldSpots.Add(Id, Data.Regions[Id].Center + FVector2D(Id % 2 ? 6.0 : -7.0, Id % 5 ? 5.0 : -8.0)); }
	}
	for (int32 R = 0; R < Raids; ++R)
	{
		// A raid as the game sends one: from a town to one of its neighbours', or theirs, by one to four groups.
		int32 From = INDEX_NONE, To = INDEX_NONE;
		for (int32 Try = 0; Try < 400 && (To == INDEX_NONE || Data.Regions[From].Owner == Data.Regions[To].Owner); ++Try)
		{
			From = Luck.RandHelper(Data.Regions.Num());
			To = From;
			const int32 Steps = 1 + Luck.RandHelper(5);
			for (int32 Step = 0; Step < Steps && Data.Regions[To].Neighbors.Num() > 0; ++Step) { To = Data.Regions[To].Neighbors[Luck.RandHelper(Data.Regions[To].Neighbors.Num())]; }
			if (To == From) { To = INDEX_NONE; }
		}
		if (To == INDEX_NONE) { continue; }
		FSortie Sortie;
		Sortie.bValid = true;
		Sortie.From = From;
		Sortie.Region = To;
		Sortie.To = Data.Regions[To].Center;
		Sortie.Nation = Data.Regions[From].Owner;
		Sortie.bBombers = R % 7 != 6;
		Sortie.bNight = R % 3 == 1;
		Sortie.bEscort = R % 2 == 0;
		Sortie.Flak = Luck.RandHelper(4);
		Sortie.Meet = R % 4 == 3 ? FString() : Data.Regions[To].Owner;
		Sortie.MeetFrom = R % 4 == 1 ? INDEX_NONE : Data.Regions[To].Neighbors.Num() > 0 ? Data.Regions[To].Neighbors[0] : To;
		Sortie.Loss = Luck.FRandRange(0.0f, 0.35f);
		if (R % 5 == 4)
		{
			// (a strike from the ships, on a place at sea: no town under it)
			Sortie.bFromSea = true;
			Sortie.FromPoint = Data.Regions[From].Center + FVector2D(40.0, 60.0);
			Sortie.Region = INDEX_NONE;
			Sortie.To = Data.Regions[To].Center + FVector2D(25.0, -30.0);
		}
		const std::string Here = std::string(*Data.Regions[From].Name) + " to " + *Data.Regions[To].Name + " by " + *Sortie.Nation;
		const int32 Groups = R % 4 == 0 ? 1 + Luck.RandHelper(4) : 1;
		const FVector Aim = Map->SurfacePoint(Sortie.To.X, Sortie.To.Y, 0.3);
		Map->LastAskedFocus = Aim;
		const double Began = World->Now, Distance = Luck.FRandRange(1200.0f, 7000.0f);
		for (int32 Group = 0; Group < Groups; ++Group) { Map->FlySortie(Sortie); }
		Night += Sortie.bNight && Sortie.bBombers ? 1 : 0;
		if (!bOld && Map->Flights.Num() > 0 && Map->Flights[0].True.IsValid())
		{
			const FTrueRaid& Raid = *Map->Flights[0].True;
			Legs.push_back(Raid.Leg / U / (Raid.Wings / U));
			++Flew[*Raid.Bomber.Name];
			Fell += Raid.Plan.Down;
		}
		// Where the fighters that meet it have to take off and land: the airfield the rules name, the town's own, or the nearest of theirs.
		FVector2D FieldAt;
		const bool bField = Map->MeetersField(Sortie, Sortie.To, FieldAt);
		Check(bField == (Data.Regions.IsValidIndex(Sortie.MeetFrom) || Data.Regions.IsValidIndex(Sortie.Region)), "a raid on a town is met from no field", Here);
		if (bField)
		{
			const int32 Named = Data.Regions.IsValidIndex(Sortie.MeetFrom) ? Sortie.MeetFrom : Sortie.Region;
			Check(!Map->AirfieldSpots.Contains(Named) || FMath::Abs(Map->WrapX(FieldAt.X) - Map->WrapX(Map->AirfieldSpots[Named].X)) + FMath::Abs(FieldAt.Y - Map->AirfieldSpots[Named].Y) < 0.01, "the fighters do not use the airfield that is there", Here);
			for (const FCampaignRegion& Province : Data.Regions)
			{
				Check(FVector2D::Distance(FVector2D(Map->WrapX(FieldAt.X), FieldAt.Y), Province.Center) > 1.0, "the fighters come from the middle of a town", Here + " at " + *Province.Name);
			}
		}
		std::vector<FVector2D> Starts(4), Lands(4);
		std::vector<int32> Met(4, 0);
		std::vector<double> WheelsAt(4, 0.0);
		int32 FieldId = INDEX_NONE;
		FVector2D Again;
		Map->MeetersField(Sortie, Sortie.To, Again, &FieldId);
		Check(FieldId == INDEX_NONE || Map->AirfieldSpots.Contains(FieldId), "a field that is not there", Here);
		int32 Models = Parts();
		// (thirty pictures a second, in step with nothing)
		struct FBillow { FVector At; double Radius; float Alpha; double Worn; uint32 Which; };
		std::vector<FBillow> Billows, BillowsWere;
		for (int32 Frame = 0; World->Now < Began + 11.3; ++Frame)
		{
			World->Now += 1.0 / 30.0 + 0.001 * Luck.GetFraction();
			Map->UpdateSorties();
			const int32 Have = Parts();
			if (!bOld)
			{
				Check(Have - Models <= 2 + (Sortie.bNight ? Groups : 0), "too many models are made in one frame", Here + ": " + std::to_string(Have - Models));
				MostModels = std::max(MostModels, double(Have - Models));
			}
			Models = Have;
			if (bOld) { continue; }
			double Up = 0.0;
			for (ACampaignMapActor::FFlight& Flight : Map->Flights)
			{
				Check(Flight.True.IsValid(), "a raid is flown the old way", Here);
				if (!Flight.True.IsValid()) { continue; }
				FTrueRaid& Raid = *Flight.True;
				Check(Whole(Flight.At) && Whole(Flight.Dir) && Whole(Flight.RivalAt) && Flight.Share > 0.0, "the leader is nowhere", Here);
				auto Look = [&](const FTrueRaid::FMachine& Machine)
				{
					if (!Machine.bShown) { return; }
					Up += 1.0;
					Check(Whole(Machine.At) && Whole(Machine.Ahead) && Machine.Size > 0.0, "a machine is nowhere", Here);
					const FVector2D On = Map->WorldToMap(Machine.At);
					const double Ground = Map->SurfacePoint(On.X, On.Y, 0.0).Z;
					if (Machine.At.Z < Ground - 0.1 * U && !(&Machine >= Raid.Bombers && &Machine < Raid.Bombers + Raid.Plan.Planes && TheaterMapRaid::LostAs(Raid.Plan, int(&Machine - Raid.Bombers)) >= 0)) { Check(false, "a machine flies through a hill", Here + ": " + std::to_string((Ground - Machine.At.Z) / U) + " under at " + std::to_string(Flight.Share)); }
					if (Machine.Mesh)
					{
						const FTransform Stands = Machine.Mesh->GetRelativeTransform();
						Check(Stands.GetLocation().Equals(Machine.At, 0.01), "a model is not where its machine is", Here);
						// (a model's front is toward -X)
						Check(FVector::DotProduct(Stands.GetRotation().RotateVector(-FVector::ForwardVector), Machine.Ahead) > 0.999, "a model does not point where it flies", Here);
						if (Frame % 40 == 0) { for (const auto& Section : Machine.Mesh->Sec) { Points += Section.ProcVertexBuffer.Num() > 0 ? 1 : 0; } }
					}
				};
				if (Flight.Share > 0.35 && Flight.Share < 0.5)
				{
					for (int32 K = 0; K < Raid.Plan.Planes; ++K) { Check(!Raid.Bombers[K].bShown || Raid.Bombers[K].Mesh, "a bomber without a model", Here + " " + *Raid.Bomber.Name); }
					Check(Raid.Bomber.Model.Vertices.Num() > 100, "a bomber of no shape", *Raid.Bomber.Name);
				}
				if (&Flight == &Map->Flights[0])
				{
					for (int32 K = 0; K < Raid.Rivals && K < 4; ++K)
					{
						if (!Raid.RivalAt[K].bShown) { continue; }
						Lands[K] = Map->WorldToMap(Raid.RivalAt[K].At);
						if (Met[K]++ == 0) { Starts[K] = Lands[K]; }
						// (those with a field stand on it as the raid begins, at a size of their own, on their wheels, and again as it ends; never a dot)
						Check(Raid.Plan.bField == bField, "the first group is not met from the field that is free", Here);
						Check(!Raid.Plan.bField || Raid.RivalAt[K].Size > 0.35 * 5.5 * Raid.Rival.Metre, "a fighter shrinks to nothing", Here + ": " + std::to_string(Raid.RivalAt[K].Size / Raid.Rival.Metre));
						if (Raid.Plan.bField && Raid.RivalAt[K].Aloft <= 0.0)
						{
							WheelsAt[K] += 1.0;
							// (on the field's own height; where a hill pokes through that, on the hill)
							const double Hill = Map->SurfacePoint(Lands[K].X, Lands[K].Y, 0.0).Z, High = Raid.RivalAt[K].At.Z - (FieldId != INDEX_NONE ? FMath::Max(Map->FieldRowOf(FieldId).At.Z, Hill) : Hill);
							Check(High > 0.1 * U && High < 1.2 * U, "a fighter stands in the air or in the ground", Here + ": " + std::to_string(High / U));
						}
					}
				}
				for (const auto& Machine : Raid.Bombers) { Look(Machine); }
				for (const auto& Machine : Raid.GuardAt) { Look(Machine); }
				for (const auto& Machine : Raid.RivalAt) { Look(Machine); }
				// The guns under it, the guns on both sides, and a searchlight.
				FVector At;
				double Size = 0.0;
				Map->FireAtTrueRaid(Flight, Luck, Frame % 3 == 0 ? 2.0 : 0.0, At, Size);
				Check(Whole(At) && Size > 0.0, "a burst of flak is nowhere", Here);
				if (Frame % 3 != 0) { for (const auto& Machine : Raid.Bombers) { Check(!Machine.bShown || FVector::Dist(At, Machine.At) > 0.35 * Raid.Wings, "a burst goes off in a machine", Here); } }
				for (int32 Gun = 0; Gun < 7; ++Gun)
				{
					FVector Muzzle, Mark;
					if (Map->RaidGunfire(Flight, Gun, Muzzle, Mark)) { Check(Whole(Muzzle) && Whole(Mark) && !Muzzle.Equals(Mark, 0.1), "a gun fires at nothing", Here); }
				}
				TArray<FVector> Seen;
				Map->RaidMachines(Flight, Seen, true);
				Check(Seen.Num() == Raid.Plan.Planes, "the searchlights lose count", Here);
				if (Sortie.bNight && Seen.Num() > 0) { Map->HoldInBeam(Flight, Seen[Frame / 20 % Seen.Num()], Frame / 10 % 3 == 0 ? 0.0f : 0.8f); }
			}
			MostMachines = std::max(MostMachines, Up);
			Machines += Up;
			// All that is drawn of them.
			FDrawn Drawn;
			FVector Heap = FVector::ZeroVector;
			auto Sound = [&](const FVector& At, double Radius, double Alpha, const char* What)
			{
				Check(Whole(At) && std::isfinite(Radius) && Radius > 0.0 && Radius < 60.0 * U && Alpha >= 0.0 && Alpha <= 1.5, What, Here + ": " + std::to_string(Radius / U) + " units, " + std::to_string(Alpha));
			};
			auto NewHeap = [&](const FVector& At) { ++Drawn.Heaps; Heap = At; Check(Whole(At), "a heap is nowhere", Here); };
			auto Lump = [&](const FVector& At, double Radius, const FLinearColor& Ink, float Alpha, double Worn, uint32 Which) { ++Drawn.Lumps; Billows.push_back({ At, Radius, Alpha, Worn, Which }); Sound(At, Radius, Alpha, "a billow is nowhere"); Check(Ink.R >= 0.0f && Ink.G >= 0.0f && Ink.B >= 0.0f && Worn >= 0.0 && Worn <= 1.0, "a billow of no colour", Here + " worn " + std::to_string(Worn)); Check(Drawn.Heaps > 0, "a billow before its heap", Here); };
			auto Tongue = [&](const FVector& At, double Broad, double High, double, int32 Which, float Strength) { ++Drawn.Tongues; Sound(At, Broad + High, Strength, "a flame is nowhere"); Check(Which >= 0 && Which < 16, "a flame that is not on the sheet", Here); };
			auto Blaze = [&](const FVector& At, int32, double Size, float Strength) { ++Drawn.Blazes; Sound(At, Size, Strength, "a fire is nowhere"); };
			auto Fume = [&](const FVector& At, int32, double Size, const TheaterMapSmoke::FPlume& Plume, float Strength, double Reached, float Under) { Check(Under >= 0.0f && Under < 0.8f && (Sortie.bNight || Under == 0.0f), "a smoke lit too strongly, or by day", Here); ++Drawn.Fumes; Drawn.Lumps += Plume.Count; Sound(At, Size, Strength, "a smoke is nowhere"); Check(Reached >= 0.0, "a smoke that sinks", Here); };
			auto Light = [&](const FVector& At, double Radius, const FLinearColor&, float Strength) { ++Drawn.Lights; Sound(At, Radius, Strength, "a light is nowhere"); };
			auto Shade = [&](const FVector& At, double Radius, float Alpha) { ++Drawn.Shades; Sound(At, Radius, Alpha, "a shadow is nowhere"); };
			auto Streak = [&](const FVector& At, const FVector& Along, double Long, double Wide, const FLinearColor&, float Alpha) { ++Drawn.Streaks; Sound(At, Long + Wide, Alpha, "a bomb is nowhere"); Check(Along.Size() > 0.5, "a bomb that points nowhere", Here); };
			FRaidBrush Brush{ NewHeap, Lump, Tongue, Blaze, Fume, Light, Shade, Streak, Streak };
			Brush.Now = World->Now;
			Brush.Distance = Distance;
			Brush.Focus = Aim;
			Brush.Downwind = FVector(0.25, 0.9, 0.0).GetSafeNormal();
			Brush.Sun = FVector(0.55, 0.25, -0.8).GetSafeNormal();
			Brush.Moon = Sortie.bNight ? 1.0f : 0.0f;
			Map->DrawTrueRaids(Brush);
			Brush.Up = FVector(0.42, 0.0, 0.91).GetSafeNormal();
			Brush.Right = FVector(0.0, 1.0, 0.0);
			Brush.Eye = Aim + FVector(-0.42, 0.0, 0.91) * Distance;
			World->Viewer->PlayerCameraManager->From = Brush.Eye;
			World->Viewer->PlayerCameraManager->Looks = FRotator(-65.0, 0.0, 0.0);
			for (const ACampaignMapActor::FFlight& Flight : Map->Flights)
			{
				// (a burst of flak, as UpdateSmoke fires them)
				if (Frame % 4 == 0 && Map->FlakBursts.Num() < 3) { auto& Shot = Map->FlakBursts.AddDefaulted_GetRef(); Shot.At = Flight.At; Shot.Born = World->Now; Shot.bTorn = true; }
			}
			Map->LightTrueRaids(Brush);
			Map->NightNow = Brush.Moon;
			Map->UpdateSearchlights(static_cast<float>(Distance));
			int32 Lamps = 0;
			for (const auto& Kept : Map->RaidLamps)
			{
				const UPointLightComponent* Lamp = Kept.Get();
				Check(Lamp && !Lamp->bCastShadows && Lamp->IntensityUnits == ELightUnits::Candelas, "a lamp of another kind", Here);
				if (!Lamp || !Lamp->IsVisible() || Lamp->Intensity <= 0.0f) { continue; }
				++Lamps;
				const FVector At = Lamp->GetComponentLocation();
				const FVector2D On = Map->WorldToMap(At);
				const double Over = At.Z - Map->SurfacePoint(On.X, On.Y, 0.0).Z;
				Brightest = std::max(Brightest, double(Lamp->Intensity));
				Check(Whole(At) && Over > 2.0 && Over < 16.0 * U, "a lamp in the ground or far over it", Here + ": " + std::to_string(Over / U));
				Check(Lamp->Intensity < 16.0f && Lamp->AttenuationRadius > 100.0f && Lamp->AttenuationRadius < 500.0f, "a lamp too strong or too wide", Here + ": " + std::to_string(Lamp->Intensity));
				Check(FVector::Dist2D(At, Aim) < 1.6 * Distance + 2500.0 + 60.0 * U, "a lamp far from what is seen", Here);
			}
			Check(Lamps <= TheaterMapRaid::MostLamps && (Sortie.bNight || Lamps == 0), "too many lamps, or lamps by day", Here + ": " + std::to_string(Lamps));
			if (Sortie.bNight) { ++LampsBy[std::min(Lamps, TheaterMapRaid::MostLamps)]; SumLamps += Lamps; NightFrames += 1.0; }
			Check(Sortie.bNight || Map->RaidLightMesh->GetNumSections() == 0, "tracer or flares by day", Here);
			for (const auto& Section : Map->RaidLightMesh->Sec)
			{
				MostRounds = std::max(MostRounds, Section.ProcIndexBuffer.Num() / 3.0);
				for (const auto& Vertex : Section.ProcVertexBuffer)
				{
					Check(Whole(Vertex.Position), "a light of the raid is nowhere", Here);
					const FVector2D On = Map->WorldToMap(Vertex.Position);
					Check(FVector::Dist2D(Vertex.Position, Aim) < 80.0 * U && Vertex.Position.Z < Aim.Z + 40.0 * U, "a round far from the town", Here + ": " + std::to_string(FVector::Dist2D(Vertex.Position, Aim) / U));
				}
			}
			for (const auto& Beam : Map->LitBeams)
			{
				++BeamsLit;
				const FVector2D On = Map->WorldToMap(Beam.Lamp);
				Check(Whole(Beam.Lamp) && Beam.Way.Z > 0.2 && Beam.Long > 0.0 && Beam.Long < 140.0 * U, "a searchlight that lies down", Here + ": " + std::to_string(Beam.Way.Z) + ", " + std::to_string(Beam.Long / U));
				Check(Map->GroundAt(Map->WrapX(On.X), On.Y) > 0.0f, "a searchlight in the sea", Here);
			}
			// (smoke stays where it stands and thins: none of it is gone, or elsewhere, from one frame to the next)
			for (const FBillow& Old : BillowsWere)
			{
				if (Old.Alpha < 0.25f || Old.Worn < 0.47) { continue; } // (the flash and the fire are gone in no time, as they should be)
				bool bStill = false;
				for (const FBillow& One : Billows) { bStill = bStill || (One.Which == Old.Which && One.Alpha > Old.Alpha - 0.15f && FVector::Dist(One.At, Old.At) < 0.5 * Old.Radius); }
				Check(bStill, "a billow is gone from one frame to the next", Here + ": " + std::to_string(Old.Alpha) + " worn " + std::to_string(Old.Worn) + ", in frame " + std::to_string(Frame));
			}
			BillowsWere.swap(Billows);
			Billows.clear();
			MostLumps = std::max(MostLumps, double(Drawn.Lumps));
			SumLumps += Drawn.Lumps;
			Frames += 1.0;
		}
		for (int32 K = 0; K < 4 && !bOld && Groups == 1; ++K)
		{
			if (Met[K] == 0) { continue; }
			++Meeters;
			if (!bField) { continue; }
			Check(WheelsAt[K] > 20.0, "a fighter hardly touches its field", Here + ": " + std::to_string(WheelsAt[K]) + " frames");
			const auto Off = [&](const FVector2D& At) { return FVector2D::Distance(FVector2D(Map->OverSeam() ? Map->NearX(At.X, FieldAt.X) : At.X, At.Y), FieldAt); };
			FarStart = std::max(FarStart, Off(Starts[K]));
			FarLand = std::max(FarLand, Off(Lands[K]));
			Check(Off(Starts[K]) < 6.5, "a fighter does not take off from its field", Here + ": " + std::to_string(Off(Starts[K])) + " units off");
			Check(Off(Lands[K]) < 6.5, "a fighter does not land on its field", Here + ": " + std::to_string(Off(Lands[K])) + " units off");
		}
		Check(Map->Flights.Num() == 0, "a raid is still in the air after its time", Here);
		Map->FlakBursts.Reset();
		Map->UpdateSearchlights(static_cast<float>(Distance));
		Check(Map->BeamMesh->GetNumSections() == 0, "a searchlight that stays on after the raid", Here);
		if (!bOld)
		{
			// (the fighters that have landed stand there still while the eye is there, and are gone when it is not)
			Check(Parts() - Bare == Map->RaidLanded.Num() && Map->RaidLanded.Num() <= 4, "a raid leaves something on the table", Here + ": " + std::to_string(Parts() - Bare));
			Check(Map->RaidLanded.Num() == (bField && !Sortie.Meet.IsEmpty() ? 4 : 0) || Distance < 1500.0, "the fighters that have landed are gone", Here + ": " + std::to_string(Map->RaidLanded.Num()));
			Stood += Map->RaidLanded.Num();
			Map->SortieSeenFrom = static_cast<float>(Distance);
			Map->LastAskedFocus = Aim + FVector(0.0, 3.0 * Distance + 4000.0, 0.0);
			Map->UpdateSorties();
		}
		Check(Parts() == Bare, "a raid leaves something on the table for good", Here + ": " + std::to_string(Parts() - Bare));
		if (!bOld)
		{
			for (const auto& Hit : Map->RaidHits) { Fires += Hit.bFire ? 1 : 0; Splashes += Hit.bSea ? 1 : 0; ++Struck; Check(Hit.When <= World->Now && World->Now - Hit.When < 40.0, "a hit of another time", Here); }
			// (now and then all burns out before the next)
			if (R % 6 == 5)
			{
				World->Now += 30.0;
				auto None = [](auto&&...) {};
				FRaidBrush Brush{ None, None, None, None, None, None, None, None, None };
				Brush.Now = World->Now;
				Brush.Moon = 1.0f;
				Brush.Focus = Aim;
				Brush.Distance = Distance;
				Map->DrawTrueRaids(Brush);
				Check(Map->RaidHits.Num() == 0, "a fire that never goes out", Here);
				Map->LightTrueRaids(Brush);
				int32 Left = Map->RaidLightMesh->GetNumSections();
				for (const auto& Kept : Map->RaidLamps) { Left += Kept.Get()->Intensity > 0.0f ? 1 : 0; }
				Check(Left == 0 && Map->TownsLamped.Num() == 0, "a lamp that burns on when the fires are out", Here);
				Map->PutOutRaidLamps();
				for (const auto& Kept : Map->RaidLamps) { Check(!Kept.Get()->IsVisible(), "a lamp that is kept for nothing", Here); }
			}
		}
	}
	if (!bOld && !Legs.empty())
	{
		std::sort(Legs.begin(), Legs.end());
		std::printf("  the way out, in wingspans: shortest %.0f, one in ten under %.0f, half under %.0f, longest %.0f; under eight: %.0f%%\n", Legs.front(), Legs[Legs.size() / 10], Legs[Legs.size() / 2], Legs.back(),
			100.0 * (std::lower_bound(Legs.begin(), Legs.end(), 8.0) - Legs.begin()) / Legs.size());
		std::printf("  machines in the air at once: up to %.0f, %.1f on average; billows up to %.0f, %.0f on average; models made in one frame: up to %.0f\n", MostMachines, Machines / std::max(Frames, 1.0), MostLumps, SumLumps / std::max(Frames, 1.0), MostModels);
		std::printf("  %d fighters that met them: from their field at the start at most %.1f units, at the end %.1f; %d of them stood on by their runway\n", Meeters, FarStart, FarLand, Stood);
		std::printf("  %d by night, %d bombers lost, %d bombs and machines struck, %d of them in the sea, %d fires; %d explosions heard; flown by", Night, Fell, Struck, Splashes, Fires, Heard);
		for (const auto& Each : Flew) { std::printf(" %s", Each.first.c_str()); }
		std::printf("\n  by night: %.1f lamps on average, the strongest %.1f cd, frames by number of lamps:", SumLamps / std::max(NightFrames, 1.0), Brightest);
		for (const int64 Many : LampsBy) { std::printf(" %lld", static_cast<long long>(Many)); }
		std::printf("; flares and tracer up to %.0f triangles; %.1f searchlights on average\n", MostRounds, BeamsLit / std::max(NightFrames, 1.0));
	}
	if (bOld) { std::printf("  the old way: %d battle smokes\n", Smoked); Check(Smoked > 0, "the old raid strikes nothing"); }
	std::printf("%d raids, %lld checks, %lld faults\n", Raids, static_cast<long long>(Checks), static_cast<long long>(Faults));
	return Faults > 0;
}
