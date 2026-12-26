// The proof for tc.Speed.GroundAhead (Campaign/GroundAhead.cpp), 25 December 2026: the campaign table's ground, its paint and
// its pictures, made by the game's own code against hand-written stand-ins for Unreal, in the very lines that
// ACampaignMapActor::BuildMap, PaintGround and BuildWorld make them by (pieces.py cuts them out of the actor's file). run.sh
// builds this twice, on the tree as it stood before the switch and on the tree as it stands, and holds what the two leave
// behind against each other byte for byte.
//
//   ahead_proof <TheaterCommand folder> <file to write> [-Theater... words of the launch]
//
// From the environment: HEAD, the seconds between the module's start and the table's (0 without it); SHIPLIST, variables set before the
// module starts, as the ship list sets its rows ("tc.Speed.GroundAhead=1,tc.Speed.RiversNear=1"); LATER, variables set
// after it and before the table; WORDS_LATER, words added to the launch's line in between; SCALE, the actor's height scale;
// QUIT, the module ends without a table; HANDS, how many threads a loop is spread over.
#include "CoreMinimal.h"

// (the terrain, the painter and the map's data keep a few of their lists to themselves: the proof writes those too)
#define private public
#include "Campaign/CampaignGround.h"
#include "Campaign/CampaignMapData.h"
#include "Campaign/CampaignTerrain.h"
#undef private
#include "Async/ParallelFor.h"
#include "Campaign/CampaignTextures.h"
#include "Campaign/CampaignTrueLand.h"
#include "Campaign/TheaterSpeed.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#if defined(PROOF_AHEAD)
#include "Campaign/CampaignWorldJoin.h"
#include "Campaign/GroundAhead.h"
#endif

std::vector<UTexture2D*> GPictures;
UTexture2D* UTexture2D::CreateTransient(int32 W, int32 H, int, const FName& N)
{
	UTexture2D* Made = new UTexture2D;
	Made->Name = N.S;
	Made->X = W;
	Made->Y = H;
	Made->Data.Mips.Add(new FTexture2DMipMap(W, H, 1)); // (the engine's comes with its first level's place)
	GPictures.push_back(Made);
	return Made;
}

namespace
{
	TAutoConsoleVariable<int32> CVarHeightsOnce(TEXT("tc.Speed.HeightsOnce"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarRiversNear(TEXT("tc.Speed.RiversNear"), 0, TEXT(""));
	TAutoConsoleVariable<int32> CVarSunMarch(TEXT("tc.Speed.SunMarch"), 0, TEXT(""));

	FILE* Out = nullptr;
	void Put(const void* Bytes, size_t Count) { fwrite(Bytes, 1, Count, Out); }
	template <class T> void PutIt(const T& One) { Put(&One, sizeof(One)); }
	void PutIt(const FString& One) { const int32 N = One.Len(); Put(&N, sizeof(N)); Put(*One, N); }
	void PutIt(const std::string& One) { PutIt(FString(One)); }
	template <class T> void PutList(const TArray<T>& List) { const int32 N = List.Num(); Put(&N, sizeof(N)); if (N > 0) { Put(List.GetData(), sizeof(*List.GetData()) * static_cast<size_t>(N)); } }
	template <class T> void PutLists(const TArray<TArray<T>>& Lists) { PutIt(Lists.Num()); for (const TArray<T>& One : Lists) { PutList(One); } }
	void PutBox(const FBox2D& Box) { PutIt(Box.Min); PutIt(Box.Max); PutIt(Box.bIsValid); }

	void PutData(const FCampaignMapData& D)
	{
		for (const double One : { D.Width, D.Height, D.WorldMinX, D.WorldMinY, D.WorldWidth, D.WorldHeight, D.ShiftX, D.Lon0, D.Lat0, D.GridCell }) { PutIt(One); }
		PutIt(D.bWorld); PutIt(D.bFar); PutIt(D.bLoaded); PutIt(D.FirstBeyond); PutIt(D.GridNX); PutIt(D.GridNY); PutIt(D.GridMin); PutIt(D.GridMax);
		PutBox(D.Charted);
		{
			// (the folder the tree stands in is not part of what is read)
			std::string From = D.SourceDescription.S;
			for (size_t At = From.find(GProjectDir); At != std::string::npos; At = From.find(GProjectDir)) { From.erase(At, GProjectDir.size()); }
			PutIt(From);
		}
		PutLists(D.Land); PutLists(D.LandHoles); PutLists(D.RuledRivers); PutList(D.RuledBroad); PutList(D.GridStart); PutList(D.GridRegions);
		for (const FCampaignLake& L : D.Lakes) { PutIt(L.Name); PutIt(L.Level); PutIt(L.Label); PutList(L.Outline); }
		for (const FCampaignRegion& R : D.Regions)
		{
			PutIt(R.Id); PutIt(R.Name); PutIt(R.Owner); PutIt(R.Lawful); PutIt(R.Home); PutIt(R.Terrain); PutIt(R.VictoryPoints); PutIt(R.Factories);
			for (const bool One : { R.bCapital, R.bPort, R.bOil, R.bOre, R.bDepot, R.bColony, R.bIslet }) { PutIt(One); }
			PutIt(R.FortLevel); PutIt(R.Center); PutIt(R.Centroid); PutLists(R.Polygons); PutList(R.Neighbors); PutBox(R.Bounds); PutIt(R.Area);
		}
		for (const auto& Pair : D.Nations) { PutIt(Pair.Key); PutIt(Pair.Value.Tag); PutIt(Pair.Value.Name); PutIt(Pair.Value.Adjective); PutIt(Pair.Value.Color); PutIt(Pair.Value.Alignment); }
		for (const FString& One : D.League) { PutIt(One); }
		for (const FCampaignCorps& C : D.Corps) { PutIt(C.Nation); PutIt(C.Name); PutIt(C.Kind); PutIt(C.Divisions); PutIt(C.RegionId); PutIt(C.General); }
		for (const FCampaignSeaZone& S : D.Seas) { PutIt(S.Name); PutIt(S.Center); }
		for (const auto& Pair : D.RegionByName) { PutIt(Pair.Key); PutIt(Pair.Value); }
		const FChartChoice& Choice = FCampaignMapData::ChartChoice();
		for (const bool One : { Choice.bWideAsked, Choice.bWholeWished, Choice.bForced, Choice.bStageFar, Choice.bLaid, Choice.bWideLaid, Choice.bWholeLaid }) { PutIt(One); }
	}

	void PutTerrain(const FCampaignTerrain& T)
	{
		for (const double One : { T.OriginX, T.OriginY, T.ExtentX, T.ExtentY, T.Cell, T.WorldShiftX }) { PutIt(One); }
		PutIt(T.NX); PutIt(T.NY); PutIt(T.ElevationWidth); PutIt(T.ElevationHeight);
		PutList(T.Height); PutList(T.Coverage); PutList(T.ShoreDistance); PutList(T.Roughness); PutList(T.Region); PutList(T.BorderDistance); PutList(T.Elevation);
		for (const int32 One : T.Raised) { PutIt(One); }
		// (and that it still reads its heights where they are, whoever holds the list: a place in every tenth of the sheet)
		for (int32 J = 0; J <= 10; ++J)
		{
			for (int32 I = 0; I <= 10; ++I) { PutIt(T.MetresAt(T.OriginX + T.ExtentX * I / 10.0, T.OriginY + T.ExtentY * J / 10.0)); PutIt(T.FineLandHeightAt(T.OriginX + T.ExtentX * I / 10.0, T.OriginY + T.ExtentY * J / 10.0)); }
		}
	}

	void PutGround(const FCampaignGround& G)
	{
		for (const int32 One : { G.NX, G.NY, G.WetScale, G.WetNX, G.WetNY, G.WaterNX, G.WaterNY }) { PutIt(One); }
		PutIt(G.WetReach); PutIt(G.WaterStep); PutIt(G.PlainsLightness);
		PutIt(G.CoarseSea == nullptr); PutIt(G.CoarseShape == nullptr); PutIt(G.Sieges.Num());
		PutList(G.Ground); PutList(G.Tint); PutList(G.Relief); PutList(G.Masks); PutList(G.Cover); PutList(G.Lie); PutList(G.Wet); PutList(G.WetInk); PutList(G.Water); PutList(G.Surf);
		PutList(G.Occupied); PutList(G.GroundR); PutList(G.GroundG); PutList(G.GroundB); PutList(G.ShoreRegion); PutList(G.RegionSnow);
	}

	size_t PutPicture(UTexture2D& T)
	{
		PutIt(T.Name);
		for (const int32 One : { T.X, T.Y, T.SRGB, T.Filter, T.LODGroup, T.AddressX, T.AddressY, T.CompressionSettings, T.Sent }) { PutIt(One); }
		PutIt(T.NeverStream);
		PutIt(T.Data.Mips.Num());
		size_t Bytes = 0;
		for (int32 K = 0; K < T.Data.Mips.Num(); ++K)
		{
			FTexture2DMipMap& M = T.Data.Mips[K];
			PutIt(M.X); PutIt(M.Y);
			Put(M.BulkData.B.data(), M.BulkData.B.size());
			Bytes += M.BulkData.B.size();
		}
		return Bytes;
	}

	// ---- what the actor's lines name, beside the ground itself

	template <class T> struct TObjectPtr
	{
		T* P = nullptr;
		TObjectPtr() {} TObjectPtr(T* X) : P(X) {}
		operator T*() const { return P; } T* operator->() const { return P; } T* Get() const { return P; }
	};
	/** A material that writes down what it is given, in the order it is given it. */
	struct UMaterialInstanceDynamic
	{
		void* Parent = nullptr;
		std::string Given;
		static UMaterialInstanceDynamic* Create(void*, void*) { return new UMaterialInstanceDynamic; }
		void CopyParameterOverrides(UMaterialInstanceDynamic* From) { Given += "(" + From->Given + ")"; }
		void SetTextureParameterValue(const char* Name, UTexture2D* What) { Given += std::string(Name) + ":" + (What ? What->Name : "none") + " "; }
		void SetScalarParameterValue(const char* Name, float What) { char B[96]; snprintf(B, sizeof(B), "%s=%a ", Name, What); Given += B; }
		void SetVectorParameterValue(const char* Name, const FLinearColor& What) { char B[200]; snprintf(B, sizeof(B), "%s=%a/%a/%a/%a ", Name, What.R, What.G, What.B, What.A); Given += B; }
	};
}

#include "seam.inc"

struct ACampaignMapActor
{
	float VerticalScale = 1.0f;
	FCampaignMapData Data;
	FCampaignTerrain Terrain, WorldTerrain;
	FCampaignGround Paint, WorldPaint;
	TArray<int32> IslandShore;
	bool bLandShadows = false;
	float MasksSentFor = 0.0f, WorldSnowFor = 0.0f, WorldSouthSnowFor = 0.0f;
	FLinearColor QuiltMean = FLinearColor::White;
	TObjectPtr<UTexture2D> GroundPicture, TintPicture, ReliefPicture, MasksPicture, CoverPicture, LiePicture, FogPicture, WaterPicture, ShorePicture, DetailPicture, BumpsPicture, FieldsPicture, RipplesPicture,
		WavesPicture, HazePicture, OccupiedPicture, NoStripesPicture, WorldTintPicture, WorldReliefPicture, WorldFogPicture, WorldOccupiedPicture, WorldSnowPicture;
	TArray<UTexture2D*> WorldPictures;
	TObjectPtr<UMaterialInstanceDynamic> LandMaterial = new UMaterialInstanceDynamic, SeaMaterial = new UMaterialInstanceDynamic, WorldLandMaterial, WorldSeaMaterial;

	void LoadMaterials() {}
	void DressBeyond(UMaterialInstanceDynamic*) const {}
	void* WholeLand() const { return LandMaterial->Parent; }
	void MakeRiversTurn() {}

	void PaintGround()
	{
#include "ground.inc"
	}

	void BuildWorld()
	{
		if (!Data.bWorld)
		{
			return;
		}
#include "world.inc"
	}

	bool BuildMap()
	{
#include "table.inc"
		BuildWorld();
#if defined(PROOF_AHEAD)
		GroundAhead::Close();
#endif
		return true;
	}
};

namespace
{
	void SetAll(const char* Words)
	{
		TArray<FString> Each;
		FString(Words ? Words : "").ParseIntoArray(Each, ",", true);
		for (const FString& One : Each)
		{
			FString Name, Value;
			if (One.Split("=", &Name, &Value))
			{
				if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name)) { Variable->Set(*Value, ECVF_SetByCode); }
#if defined(PROOF_AHEAD)
				else { fprintf(stderr, "NO SUCH VARIABLE: %s\n", *Name); exit(2); }
#endif
			}
		}
	}
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "ahead_proof <TheaterCommand folder> <file to write> [-Theater... words of the launch]\n");
		return 2;
	}
	GContentDir = std::string(argv[1]) + "/Content/";
	GProjectDir = std::string(argv[1]) + "/";
	for (int K = 3; K < argc; ++K) { GCommandLine += std::string(argv[K]) + " "; }
	const auto Word = [](const char* Name) { return getenv(Name); };
	SetAll(Word("SHIPLIST"));
#if defined(PROOF_AHEAD)
	GroundAhead::Begin();
	if (Word("QUIT"))
	{
		GroundAhead::GoHome();
		fprintf(stderr, "THE MODULE ENDED with no table\n");
		return 0;
	}
#endif
	if (Word("HEAD")) { std::this_thread::sleep_for(std::chrono::duration<double>(atof(Word("HEAD")))); }
	SetAll(Word("LATER"));
	if (Word("WORDS_LATER")) { GCommandLine += Word("WORDS_LATER"); GCommandLine += " "; }
	FString Sets;
	if (FParse::Value(FCommandLine::Get(), "TheaterSet=", Sets, false)) { SetAll(*Sets); } // (TheaterSpeed::ApplyCommandLineSets, the first line of BuildMap)

	static ACampaignMapActor Table;
	if (Word("SCALE")) { Table.VerticalScale = static_cast<float>(atof(Word("SCALE"))); }
	const double Began = FPlatformTime::Seconds();
	const bool bBuilt = Table.BuildMap();
	const double Took = FPlatformTime::Seconds() - Began;

	Out = fopen(argv[2], "wb");
	PutIt(bBuilt);
	PutData(Table.Data);
	PutTerrain(Table.Terrain);
	PutTerrain(Table.WorldTerrain);
	PutGround(Table.Paint);
	PutGround(Table.WorldPaint);
	PutIt(Table.QuiltMean);
	size_t Bytes = 0;
	for (UTexture2D* One : GPictures) { Bytes += PutPicture(*One); }
	const int32 Pictures = static_cast<int32>(GPictures.size());
	PutIt(Pictures);
	for (const TObjectPtr<UMaterialInstanceDynamic>* One : { &Table.LandMaterial, &Table.WorldLandMaterial, &Table.WorldSeaMaterial }) { PutIt(One->Get() ? One->Get()->Given : std::string("none")); }
	// (the sheets of the land as it lies: painted once a run, by whoever asked first)
	if (bBuilt)
	{
		FLinearColor Mean(0, 0, 0);
		TrueLand::LeafSheet(); TrueLand::SmokeSheet(); TrueLand::TownSheet(); TrueLand::FieldsSheet(Mean);
		PutIt(Mean);
		for (size_t K = static_cast<size_t>(Pictures); K < GPictures.size(); ++K) { Bytes += PutPicture(*GPictures[K]); }
	}
	const long long Size = ftell(Out);
	fclose(Out);
	fprintf(stderr, "THE TABLE %s: %d pictures of %.1f MB, %lld bytes written, its ground made in %.3f s\n", bBuilt ? "STANDS" : "COULD NOT BE BUILT", Pictures, Bytes / 1048576.0, Size, Took);
#if defined(PROOF_AHEAD)
	GroundAhead::GoHome();
#endif
	for (UTexture2D* One : GPictures) { delete One; } // (the engine's own housekeeping: so that what the address sanitizer finds left over is ours)
	return 0;
}
