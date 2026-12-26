// The cloud test of how tc.Speed.PlainLand is laid (waste, 26 December 2026): the game's own Campaign/CampaignPlainLand.cpp on
// stand-ins for the engine (land_stand_in.h), with small made-up sheets. Turned on, each sheet's paint must be made again on the form
// that fits its pictures with all it had been told, worn by every tile and kept for the engine in the old one's place; turned off,
// on M_Land again with what was told meanwhile; and whatever is missing or does not fit leaves a sheet in a paint that does.
//
//   laid_test [-TheaterFilmMap=0]     (without the film look no sheet may leave M_Land)
#include "land_stand_in.h"

#include <cstdio>

std::vector<std::unique_ptr<UMaterialInstanceDynamic>> UMaterialInstanceDynamic::All;
std::map<std::string, UMaterialInterface*> OnDisk;
int Loads = 0;
static int32 Switch = 0;
int32 TheaterSpeed::PlainLand() { return Switch; }

namespace
{
	int Checks = 0, Failed = 0;
	void Check(bool bRight, const std::string& What)
	{
		++Checks;
		if (!bRight)
		{
			++Failed;
			printf("FAILED: %s\n", What.c_str());
		}
	}

	UMaterialInterface Whole, Wide, Plots, Home;
	UTexture2D Dry, River, Cover;

	void Pictures(FCampaignGround& Ground, const FColor& Lies)
	{
		Ground.NX = 40;
		Ground.NY = 30;
		Ground.Lie.Init(Lies, 1200);
		Ground.Relief.Init(FColor(0, 0, 0, 102), 1200);
		Ground.Ground.Init(FColor(90, 80, 60, 200), 1200);
	}

	/** The map's table as it stands when the switch is first read: Europe, the world's coarse sheet, and four fine sheets. */
	struct FTable
	{
		ACampaignMapActor Map;
		std::vector<std::unique_ptr<UProceduralMeshComponent>> Meshes;
		const FColor Slanted = FColor(247, 171, 128, 200), Square = FColor(255, 128, 60, 255);

		void Tiles(ACampaignMapActor::FLandSheet& Land, UMaterialInterface* Worn, int Count)
		{
			Land.Material = Worn;
			for (int K = 0; K < Count; ++K)
			{
				Meshes.push_back(std::make_unique<UProceduralMeshComponent>());
				Meshes.back()->Wears = Worn;
				Land.Tiles.Add(static_cast<uint64>(K), Meshes.back().get());
			}
			Land.Tiles.Add(99, nullptr);
		}
		UMaterialInstanceDynamic* Ink(float Mark)
		{
			UMaterialInstanceDynamic* One = UMaterialInstanceDynamic::Create(Map.WholeLand() ? Map.WholeLand() : &Whole, &Map);
			One->Numbers = { { "FieldsStrength", Mark }, { "WoodsFringe", 1.2f }, { "PlotEdge", 0.45f }, { "FieldBond", 0.37f } };
			One->Colours["ReliefJitter"] = FLinearColor(0.1f, 0.1f, 3.0f, 3.0f);
			One->Pictures = { { "Wet", &River }, { "WetInk", &River }, { "Cover", &Cover } };
			return One;
		}
		TSharedPtr<ACampaignMapActor::FFineSheet> Fine(int32 Key, const FColor& Lies, bool bDressed)
		{
			auto Sheet = MakeShared<ACampaignMapActor::FFineSheet>();
			Pictures(Sheet->Paint, Lies);
			Sheet->LandPaint = Ink(0.1f * Key);
			Sheet->Kept.Add(&Cover);
			Sheet->Kept.Add(Sheet->LandPaint);
			Map.FineKeep.Add(&Cover);
			Map.FineKeep.Add(Sheet->LandPaint);
			Sheet->bDressed = bDressed;
			if (bDressed) { Tiles(Sheet->Land, Sheet->LandPaint, 3); }
			Map.FineSheets.Add(Key, Sheet);
			return Sheet;
		}
		FTable()
		{
			Pictures(Map.Paint, FColor(255, 129, 128, 255));
			Pictures(Map.WorldPaint, Slanted);
			Map.WorldPaint.Lie[1199] = Square;
			Map.NoWatersPicture = &Dry;
			Map.bTrueFields = true;
			Map.LandMaterial = Ink(0.5f);
			Map.LandMaterial->Numbers = { { "FieldsStrength", 0.5f }, { "FieldBond", 0.0f } };
			Map.LandMaterial->Colours.clear();
			Map.LandMaterial->Pictures = { { "Wet", &Dry }, { "WetInk", &Dry }, { "Cover", &Cover } };
			Tiles(Map.HomeLand, Map.LandMaterial, 5);
			Map.WorldLandMaterial = Ink(0.7f);
			Tiles(Map.WorldLand, Map.WorldLandMaterial, 4);
			Fine(1, Slanted, true);
			Fine(2, Slanted, true);
			Map.FineSheets[2]->Paint.Lie[7] = Square;
			Fine(3, Slanted, false); // (still being dressed)
			Fine(4, Slanted, true);
			Map.FineSheets[4]->Land.Tiles.Reset(); // (on the shelf)
		}
		/** Every tile of a sheet wears its paint, and that is made on this one. */
		bool Wears(const ACampaignMapActor::FLandSheet& Land, const UMaterialInstanceDynamic* Paint, const UMaterialInterface& On) const
		{
			bool bAll = Land.Material == Paint && Paint && Paint->Parent.Get() == &On;
			for (const auto& Tile : Land.Tiles) { bAll &= !Tile.Value || Tile.Value->Wears == Paint; }
			return bAll;
		}
		bool KeptOnce(const ACampaignMapActor::FFineSheet& Sheet) const
		{
			int Own = 0, All = 0, Paints = 0;
			for (UObject* One : Sheet.Kept) { Own += One == Sheet.LandPaint ? 1 : 0; Paints += dynamic_cast<UMaterialInstanceDynamic*>(One) ? 1 : 0; }
			for (const TObjectPtr<UObject>& One : Map.FineKeep) { All += One.Get() == Sheet.LandPaint ? 1 : 0; }
			return Own == 1 && All == 1 && Paints == 1 && Sheet.Kept.Contains(&Cover) && Map.FineKeep.Num() == 8;
		}
	};

	void AllMade()
	{
		OnDisk.clear();
		for (UMaterialInterface* One : { &Wide, &Plots, &Home }) { OnDisk["/Game/Campaign/Materials/" + One->Called + "." + One->Called] = One; }
	}
}

int main(int argc, char** argv)
{
	for (int K = 1; K < argc; ++K) { GCommandLine += std::string(argv[K]) + " "; }
	const bool bFilm = !FCampaignGround::MarksCool();
	Whole.Called = "M_Land";
	Wide.Called = "M_PlainLandWide";
	Plots.Called = "M_PlainLandPlots";
	Home.Called = "M_PlainLandHome";
	UMaterialInterface& HomeFit = bFilm ? Home : Whole;
	UMaterialInterface& PlotsFit = bFilm ? Plots : Whole;
	UMaterialInterface& WideFit = bFilm ? Wide : Whole;
	AllMade();
	{
		FTable Table;
		ACampaignMapActor& Map = Table.Map;
		UMaterialInstanceDynamic* const First = Map.LandMaterial;
		const size_t Inks = UMaterialInstanceDynamic::All.size();
		Switch = 0;
		Map.LayPlainLand();
		Check(Map.LandMaterial == First && Loads == 0 && UMaterialInstanceDynamic::All.size() == Inks, "at 0 nothing is made and nothing loaded");
		Check(Map.WholeLand() == &Whole, "and M_Land is what Europe's sheet wears");
		Switch = 1;
		Map.LayPlainLand();
		Check(Table.Wears(Map.HomeLand, Map.LandMaterial, HomeFit), "Europe's sheet takes its own form, every tile of it");
		Check(Table.Wears(Map.WorldLand, Map.WorldLandMaterial, WideFit), "the coarse sheet, with one square field, the widest");
		Check(Table.Wears(Map.FineSheets[1]->Land, Map.FineSheets[1]->LandPaint, PlotsFit), "a fine sheet without squares the one for plots");
		Check(Table.Wears(Map.FineSheets[2]->Land, Map.FineSheets[2]->LandPaint, WideFit), "one with a square the widest");
		Check(Map.FineSheets[3]->LandPaint->Parent.Get() == &Whole, "one that is still being dressed keeps M_Land till it is done");
		Check(Table.Wears(Map.FineSheets[4]->Land, Map.FineSheets[4]->LandPaint, PlotsFit), "one on the shelf is laid too, for when it is stood up");
		for (int32 Key = 1; Key <= 4; ++Key) { Check(Table.KeptOnce(*Map.FineSheets[Key]), "a fine sheet's paint is kept for the engine, once, and the old one let go: " + std::to_string(Key)); }
		Check(Map.WholeLand() == &Whole, "what a new sheet's paint is made of is still M_Land");
		Check(Map.LandMaterial->Numbers == First->Numbers && Map.LandMaterial->Pictures == First->Pictures, "Europe's paint was told all that the one before it was");
		Check(Map.WorldLandMaterial->Numbers.at("WoodsFringe") == 1.2f && Map.WorldLandMaterial->Pictures.at("Wet") == &River && Map.WorldLandMaterial->Colours.at("ReliefJitter").B == 3.0f, "and the coarse sheet's");
		Table.Tiles(Map.FineSheets[3]->Land, Map.FineSheets[3]->LandPaint, 3);
		Map.LayPlainLand(*Map.FineSheets[3]);
		Map.FineSheets[3]->bDressed = true;
		Check(Table.Wears(Map.FineSheets[3]->Land, Map.FineSheets[3]->LandPaint, PlotsFit) && Table.KeptOnce(*Map.FineSheets[3]), "dressed, it takes its form");
		const size_t Then = UMaterialInstanceDynamic::All.size();
		const int LoadsThen = Loads;
		for (int K = 0; K < 100; ++K) { Map.LayPlainLand(); }
		Check(UMaterialInstanceDynamic::All.size() == Then && Loads == LoadsThen, "a hundred frames on nothing more is made or loaded");
		Switch = 2;
		Map.LayPlainLand();
		Check(UMaterialInstanceDynamic::All.size() == Then && Table.Wears(Map.HomeLand, Map.LandMaterial, HomeFit), "turned to another number that means on, all is as it was");
		// (what the map tells the paint meanwhile goes to the one that is worn)
		Map.LandMaterial->Numbers["Paper"] = 0.25f;
		Map.FineSheets[1]->LandPaint->Numbers["FieldsStrength"] = 0.9f;
		Switch = 0;
		Map.LayPlainLand();
		Check(Table.Wears(Map.HomeLand, Map.LandMaterial, Whole) && Table.Wears(Map.WorldLand, Map.WorldLandMaterial, Whole), "turned off, Europe and the world are in M_Land again");
		for (int32 Key = 1; Key <= 4; ++Key) { Check(Map.FineSheets[Key]->LandPaint->Parent.Get() == &Whole && Table.KeptOnce(*Map.FineSheets[Key]), "and each fine sheet"); }
		Check(Map.LandMaterial->Numbers.at("Paper") == 0.25f && Map.FineSheets[1]->LandPaint->Numbers.at("FieldsStrength") == 0.9f, "with what was told meanwhile");
		Switch = 1;
		Map.LayPlainLand();
		Check(Table.Wears(Map.HomeLand, Map.LandMaterial, HomeFit) && Loads == LoadsThen, "and on again, with nothing loaded a second time");
	}
	// What does not fit Europe's own form.
	const std::vector<std::pair<const char*, void (*)(ACampaignMapActor&)>> Unfit = {
		{ "the quilt of fields", [](ACampaignMapActor& Map) { Map.bTrueFields = false; } },
		{ "painted waters", [](ACampaignMapActor& Map) { Map.LandMaterial->Pictures["Wet"] = &River; } },
		{ "waters' ink", [](ACampaignMapActor& Map) { Map.LandMaterial->Pictures["WetInk"] = &River; } },
		{ "a jungle", [](ACampaignMapActor& Map) { Map.Paint.Lie[600].A = 140; } },
		{ "a shake in its shading", [](ACampaignMapActor& Map) { Map.LandMaterial->Colours["ReliefJitter"] = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f); } },
		{ "a fringe", [](ACampaignMapActor& Map) { Map.LandMaterial->Numbers["WoodsFringe"] = 0.1f; } },
		{ "plots with an edge", [](ACampaignMapActor& Map) { Map.LandMaterial->Numbers["PlotEdge"] = 0.1f; } },
		{ "bonded fields", [](ACampaignMapActor& Map) { Map.LandMaterial->Numbers["FieldBond"] = 0.37f; } },
	};
	for (const auto& One : Unfit)
	{
		FTable Table;
		One.second(Table.Map);
		Switch = 1;
		Table.Map.LayPlainLand();
		Check(Table.Wears(Table.Map.HomeLand, Table.Map.LandMaterial, PlotsFit), std::string("Europe's sheet with ") + One.first + " takes the form for any land without squares");
	}
	{
		FTable Table;
		Table.Map.Paint.Lie[3] = Table.Square;
		Switch = 1;
		Table.Map.LayPlainLand();
		Check(Table.Wears(Table.Map.HomeLand, Table.Map.LandMaterial, WideFit), "Europe's sheet with a square field on it takes the widest");
	}
	{
		FTable Table;
		Table.Map.FineSheets[1]->Paint.Lie.Empty();
		Switch = 1;
		Table.Map.LayPlainLand();
		Check(Table.Map.FineSheets[1]->LandPaint->Parent.Get() == &Whole, "a sheet whose pictures are gone keeps M_Land: there is nothing to ask");
	}
	{
		// (a map without the world beyond, and one where the content was not built)
		FTable Table;
		Table.Map.WorldLandMaterial = nullptr;
		Table.Map.FineSheets.Reset();
		Switch = 1;
		Table.Map.LayPlainLand();
		Check(!Table.Map.WorldLandMaterial && Table.Wears(Table.Map.HomeLand, Table.Map.LandMaterial, HomeFit), "a map of Europe alone");
		FTable Bare;
		OnDisk.clear();
		Bare.Map.LayPlainLand();
		Check(Bare.Wears(Bare.Map.HomeLand, Bare.Map.LandMaterial, Whole) && Bare.Wears(Bare.Map.WorldLand, Bare.Map.WorldLandMaterial, Whole) && Bare.Map.bPlainLandMissingSaid == bFilm, "with no form made all of it keeps M_Land, and the log says so");
		OnDisk["/Game/Campaign/Materials/M_PlainLandHome.M_PlainLandHome"] = &Home;
		FTable Half;
		Half.Map.LayPlainLand();
		Check(Half.Wears(Half.Map.HomeLand, Half.Map.LandMaterial, HomeFit) && Half.Wears(Half.Map.WorldLand, Half.Map.WorldLandMaterial, Whole), "with one of them made that one is laid");
		Half.Map.bTrueFields = false;
		Switch = 2;
		Half.Map.LayPlainLand();
		Check(Half.Wears(Half.Map.HomeLand, Half.Map.LandMaterial, Whole), "and left for M_Land when it fits no more and the one that would is missing");
		ACampaignMapActor Unbuilt;
		Switch = 1;
		Unbuilt.LayPlainLand();
		Check(!Unbuilt.LandMaterial && Unbuilt.PlainLandShown == 0, "before the map has a paint nothing is done, and it is asked again");
	}
	printf("%s: %d checks, %d failed\n", bFilm ? "laid under the film look" : "laid without the film look", Checks, Failed);
	return Failed > 0 ? 1 : 0;
}
