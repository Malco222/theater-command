#include "Campaign/CampaignTrueLand.h"

#include <vector>

#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Campaign/CampaignTextures.h"
#include "Campaign/MapCrowns.h"
#include "Campaign/MapFields.h"
#include "Campaign/MapSmoke.h"
#include "Campaign/MapTowns.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TheaterCommand.h"

namespace
{
	TAutoConsoleVariable<int32> CVarTrueWoods(
		TEXT("tc.Map.TrueWoods"), 0,
		TEXT("1: the campaign map's trees are painted leaf by leaf, stand in stands and copses and along the rivers, and lie on their own shade. 0: round green balls and cones. Needs M_MapWoods. Taken once a run; also -TheaterTrueWoods, -TheaterTrueWoods=0."));
	TAutoConsoleVariable<int32> CVarTrueFields(
		TEXT("tc.Map.TrueFields"), 0,
		TEXT("1: Europe's farmland lies in villages' lands, strips, hedges and tracks. 0: a quilt of one-toned blocks. Needs M_Land made again. Taken once a run; also -TheaterTrueFields, -TheaterTrueFields=0."));
	TAutoConsoleVariable<int32> CVarTrueRivers(
		TEXT("tc.Map.TrueRivers"), 0,
		TEXT("1: Europe's rivers swell and narrow between damp, ragged banks, with sand inside their bends. 0: even ribbons. Taken once a run; also -TheaterTrueRivers, -TheaterTrueRivers=0."));
	TAutoConsoleVariable<int32> CVarTrueSmoke(
		TEXT("tc.Map.TrueSmoke"), 0,
		TEXT("1: the campaign map's smoke is billows that spread, tear and thin away, with flames under it where something burns. 0: soft grey discs. Taken once a run; also -TheaterTrueSmoke, -TheaterTrueSmoke=0."));
	TAutoConsoleVariable<int32> CVarTrueTowns(
		TEXT("tc.Map.TrueTowns"), 0,
		TEXT("1: the campaign map's towns wear painted fronts, worn roofs, chimneys and soot, and stand on trodden ground. 0: plain walls and roofs of one clean colour. Needs M_MapTown. Taken once a run; also -TheaterTrueTowns, -TheaterTrueTowns=0."));

	bool Asked(const TCHAR* Word, const TAutoConsoleVariable<int32>& Switch, const TCHAR* On, const TCHAR* Off)
	{
		int32 Said = -1;
		if (!FParse::Value(FCommandLine::Get(), *(FString(Word) + TEXT("=")), Said) && FParse::Param(FCommandLine::Get(), Word))
		{
			Said = 1;
		}
		const bool bNow = Said >= 0 ? Said != 0 : Switch.GetValueOnAnyThread() != 0;
		UE_LOG(LogTheater, Display, TEXT("The campaign map's land: %s"), bNow ? On : Off);
		return bNow;
	}

	/** Bytes as the sheets' painters leave them (red, green, blue, alpha) into a level of a picture. */
	void AddLevel(CampaignTextures::FLevels& Out, const std::vector<uint8_t>& From, int32 Side, int32 High = 0)
	{
		const FIntPoint Size(Side, High > 0 ? High : Side); // (square, but for the towns' sheet)
		TArray<FColor>& Level = Out.Each.AddDefaulted_GetRef();
		Level.SetNumUninitialized(Size.X * Size.Y);
		for (int32 Dot = 0; Dot < Size.X * Size.Y; ++Dot)
		{
			const uint8_t* Of = From.data() + static_cast<size_t>(Dot) * 4;
			Level[Dot] = FColor(Of[0], Of[1], Of[2], Of[3]);
		}
		Out.Sizes.Add(Size);
	}

	/** A sheet in the making: painted once a run on the pool's threads, and its levels kept, so that a map opened again after a battle does not paint it again. */
	class FSheet
	{
	public:
		using FPaint = void (*)(CampaignTextures::FLevels&);
		FSheet(const TCHAR* InName, FPaint InPaint) : Name(InName), Paint(InPaint) {}
		void Begin()
		{
			if (Levels.Each.Num() > 0 || Painting.IsValid())
			{
				return;
			}
			Painting = Async(EAsyncExecution::ThreadPool, [this]()
			{
				const double Began = FPlatformTime::Seconds();
				Paint(Levels);
				Took = FPlatformTime::Seconds() - Began;
			});
		}
		const CampaignTextures::FLevels& Done()
		{
			Begin();
			if (Painting.IsValid())
			{
				const double Began = FPlatformTime::Seconds();
				Painting.Wait();
				Painting = TFuture<void>();
				UE_LOG(LogTheater, Log, TEXT("The campaign map's sheet of %s: painted in %.2f s, %.2f s of them waited for"), Name, Took, FPlatformTime::Seconds() - Began);
			}
			return Levels;
		}

	private:
		const TCHAR* Name;
		FPaint Paint;
		CampaignTextures::FLevels Levels;
		TFuture<void> Painting;
		double Took = 0.0;
	};

	void PaintLeaves(CampaignTextures::FLevels& Out)
	{
		using namespace TheaterMapCrowns;
		std::vector<uint8_t> Sheet(static_cast<size_t>(SheetSide) * SheetSide * 4, 0);
		ParallelFor(Across * Down, [&Sheet](int32 Cell) { PaintCell(Cell, Sheet); });
		float Share[Across * Down];
		for (int32 Cell = 0; Cell < Across * Down; ++Cell)
		{
			Share[Cell] = ShareOver(Sheet, SheetSide, Cell);
		}
		Out.Width = Out.Height = SheetSide;
		Out.bColour = false;
		for (int32 Side = SheetSide;; Side /= 2)
		{
			AddLevel(Out, Sheet, Side);
			if (Side == 1)
			{
				break;
			}
			std::vector<uint8_t> Next;
			Smaller(Sheet, Side, Share, Next);
			Sheet = MoveTemp(Next);
		}
	}

	void PaintSmoke(CampaignTextures::FLevels& Out)
	{
		using namespace TheaterMapSmoke;
		constexpr int32 SheetSide = Across * CellSide;
		std::vector<uint8_t> Sheet(static_cast<size_t>(SheetSide) * SheetSide * 4, 0);
		ParallelFor(Across * Down, [&Sheet](int32 Cell) { PaintCell(Cell, Sheet); });
		Out.Width = Out.Height = SheetSide;
		Out.bColour = true;
		for (int32 Side = SheetSide;; Side /= 2)
		{
			AddLevel(Out, Sheet, Side);
			if (Side == 1)
			{
				break;
			}
			std::vector<uint8_t> Next;
			Smaller(Sheet, Side, Next);
			Sheet = MoveTemp(Next);
		}
	}

	void PaintFields(CampaignTextures::FLevels& Out)
	{
		constexpr int32 Side = 2048;
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(Side * Side);
		ParallelFor(Side, [&Pixels](int32 Row)
		{
			for (int32 Dot = 0; Dot < Side; ++Dot)
			{
				const TheaterMapFields::FShare Here = TheaterMapFields::At((Dot + 0.5) * TheaterMapFields::Span / Side, (Row + 0.5) * TheaterMapFields::Span / Side);
				auto Byte = [](float Share) { return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Share * 0.5f * 255.0f), 0, 255)); }; // (half is no change)
				Pixels[Row * Side + Dot] = FColor(Byte(Here.R), Byte(Here.G), Byte(Here.B), 255);
			}
		});
		CampaignTextures::MakeLevels(Side, Side, Pixels, false, Out, true);
	}

	void PaintTowns(CampaignTextures::FLevels& Out)
	{
		namespace Towns = TheaterMapTowns;
		std::vector<uint8_t> Sheet(static_cast<size_t>(Towns::Wide) * static_cast<size_t>(Towns::High) * 4, 0);
		ParallelFor(Towns::Strips, [&Sheet](int32 Strip) { Towns::PaintStrip(static_cast<Towns::EStrip>(Strip), Sheet); });
		Out.Width = Towns::Wide;
		Out.Height = Towns::High;
		Out.bColour = false;
		// (No smaller than its strips keep apart: a smaller one would lay a roof's red over the wall beside it on the sheet.)
		for (int32 Level = 0; Level < Towns::Levels; ++Level)
		{
			const int32 Long = Towns::Wide >> Level, Deep = Towns::High >> Level;
			AddLevel(Out, Sheet, Long, Deep);
			if (Level + 1 < Towns::Levels)
			{
				std::vector<uint8_t> Next;
				Towns::Smaller(Sheet, Long, Deep, Level, Next);
				Sheet = MoveTemp(Next);
			}
		}
	}

	FSheet& Leaves() { static FSheet Kept(TEXT("trees"), &PaintLeaves); return Kept; }
	FSheet& Billows() { static FSheet Kept(TEXT("smoke"), &PaintSmoke); return Kept; }
	FSheet& Farmland() { static FSheet Kept(TEXT("fields"), &PaintFields); return Kept; }
	FSheet& Fronts() { static FSheet Kept(TEXT("house fronts"), &PaintTowns); return Kept; }
}

static_assert(TrueLand::FieldsSpan == TheaterMapFields::Span, "M_Land reads the fields' sheet as so many fields wide");

bool TrueLand::Woods()
{
	static const bool bOn = Asked(TEXT("TheaterTrueWoods"), CVarTrueWoods, TEXT("trees with leaves"), TEXT("trees as balls and cones"));
	return bOn;
}

bool TrueLand::Fields()
{
	static const bool bOn = Asked(TEXT("TheaterTrueFields"), CVarTrueFields, TEXT("fields in strips and villages' lands"), TEXT("fields as a quilt"));
	return bOn;
}

bool TrueLand::Rivers()
{
	static const bool bOn = Asked(TEXT("TheaterTrueRivers"), CVarTrueRivers, TEXT("rivers with banks and sand"), TEXT("rivers as ribbons"));
	return bOn;
}

bool TrueLand::Smoke()
{
	static const bool bOn = Asked(TEXT("TheaterTrueSmoke"), CVarTrueSmoke, TEXT("smoke in billows"), TEXT("smoke as discs"));
	return bOn;
}

bool TrueLand::Towns()
{
	static const bool bOn = Asked(TEXT("TheaterTrueTowns"), CVarTrueTowns, TEXT("towns with painted fronts and soot"), TEXT("towns in plain paint"));
	return bOn;
}

const TrueLand::FNumbers& TrueLand::Numbers()
{
	static const FNumbers Kept = []()
	{
		FNumbers N;
		FString Said;
		if (!FParse::Value(FCommandLine::Get(), TEXT("TheaterTrueLandLook="), Said, false))
		{
			return N;
		}
		struct FNamed
		{
			const TCHAR* Name;
			float* Number;
		};
		const FNamed Named[] = {
			{ TEXT("Close"), &N.Close }, { TEXT("Leaf"), &N.Leaf }, { TEXT("Shade"), &N.Shade }, { TEXT("Long"), &N.Long }, { TEXT("Floor"), &N.Floor }, { TEXT("Toward"), &N.Toward }, { TEXT("Snow"), &N.Snow }, { TEXT("SnowEven"), &N.SnowEven }, { TEXT("NearFirst"), &N.NearFirst },
			{ TEXT("FieldsNear"), &N.FieldsNear }, { TEXT("Fields"), &N.Fields },
			{ TEXT("WaterRed"), &N.WaterRed }, { TEXT("WaterGreen"), &N.WaterGreen }, { TEXT("WaterBlue"), &N.WaterBlue }, { TEXT("Sides"), &N.Sides }, { TEXT("Damp"), &N.Damp }, { TEXT("DampWide"), &N.DampWide }, { TEXT("Sand"), &N.Sand }, { TEXT("FieldsFogged"), &N.FieldsFogged },
			{ TEXT("Smoke"), &N.Smoke }, { TEXT("Flames"), &N.Flames },
			{ TEXT("Towns"), &N.Towns }, { TEXT("TownGround"), &N.TownGround }, { TEXT("TownTrees"), &N.TownTrees },
		};
		TArray<FString> Parts;
		Said.ParseIntoArray(Parts, TEXT(","));
		for (const FString& Part : Parts)
		{
			FString Name, Value;
			bool bKnown = false;
			if (Part.Split(TEXT(":"), &Name, &Value))
			{
				for (const FNamed& Each : Named)
				{
					if (FCString::Stricmp(*Name, Each.Name) == 0)
					{
						*Each.Number = FCString::Atof(*Value);
						bKnown = true;
					}
				}
			}
			UE_LOG(LogTheater, Display, TEXT("True land: %s %s"), *Part, bKnown ? TEXT("tried") : TEXT("is not a number of it"));
		}
		return N;
	}();
	return Kept;
}

void TrueLand::Begin()
{
	if (Woods())
	{
		Leaves().Begin();
	}
	if (Fields())
	{
		Farmland().Begin();
	}
	if (Smoke())
	{
		Billows().Begin();
	}
	if (Towns())
	{
		Fronts().Begin();
	}
}

UTexture2D* TrueLand::LeafSheet()
{
	return CampaignTextures::CreateFromLevels(Leaves().Done(), false, TEXT("TableLeaves"));
}

UTexture2D* TrueLand::SmokeSheet()
{
	return CampaignTextures::CreateFromLevels(Billows().Done(), false, TEXT("TableBillows"));
}

UTexture2D* TrueLand::TownSheet()
{
	return CampaignTextures::CreateFromLevels(Fronts().Done(), true, TEXT("TableFronts"), false, true);
}

UTexture2D* TrueLand::FieldsSheet(FLinearColor& OutMean)
{
	const CampaignTextures::FLevels& Levels = Farmland().Done();
	if (Levels.Each.Num() > 0 && Levels.Each.Last().Num() == 1)
	{
		const FColor Mean = Levels.Each.Last()[0];
		OutMean = FLinearColor(Mean.R * 2.0f / 255.0f, Mean.G * 2.0f / 255.0f, Mean.B * 2.0f / 255.0f);
	}
	return CampaignTextures::CreateFromLevels(Levels, true, TEXT("TableTrueFields"), false, true);
}
