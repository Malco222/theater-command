#include "Campaign/OwnMachines.h"

#include "Battle/AirShow.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignUnitTable.h"
#include "TheaterCommand.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	TAutoConsoleVariable<int32> CVarOwnMachines(
		TEXT("tc.Look.OwnMachines"), 0,
		TEXT("1: a country without a model of its own is drawn with tanks and aircraft it really had, in its own paint and mark; 0: with the plain stand-ins, as before. Release 2; off as it comes."));

	unsigned Packed(const FLinearColor& Colour)
	{
		const FColor C = Colour.ToFColor(true);
		return (static_cast<unsigned>(C.R) << 16) | (static_cast<unsigned>(C.G) << 8) | static_cast<unsigned>(C.B);
	}
}

bool OwnMachines::On()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterOwnMachines"));
	return bAsked || CVarOwnMachines.GetValueOnAnyThread() != 0;
}

NationKit::Reach OwnMachines::Reached(int32 Year)
{
	NationKit::Reach Out;
	Out.Year = Year > 0 ? Year : FMiniatureMesh::Year;
	for (const TPair<FString, FIntVector>& Each : FMiniatureMesh::DesignYears)
	{
		Out.By[TCHAR_TO_UTF8(*Each.Key)] = { Each.Value.X, Each.Value.Y, Each.Value.Z };
	}
	return Out;
}

FString OwnMachines::Named(const FString& Name, int32 Year)
{
	FString Kind, Tag;
	if (!On() || !Name.Split(TEXT(":"), &Kind, &Tag) || Tag.IsEmpty())
	{
		return Name;
	}
	const std::string Drawn = NationKit::KindFor(TCHAR_TO_UTF8(*Name), std::string(), Reached(Year));
	return Drawn.empty() ? Name : FString(UTF8_TO_TCHAR(Drawn.c_str())) + TEXT(":") + Tag;
}

void OwnMachines::TellAirShow(int32 Year)
{
	AirShow::SetOwnMachines(On(), Reached(Year));
	if (On())
	{
		UE_LOG(LogTheater, Log, TEXT("Air battle: the countries' own machines are on (tc.Look.OwnMachines), those of %d."), Year);
	}
}

NationKit::Emblem OwnMachines::EmblemOf(const FString& Tag)
{
	NationKit::Emblem Out;
	for (const UnitTable::FInsigniaLayer& Each : UnitTable::Insignia(Tag))
	{
		NationKit::Layer L;
		switch (Each.Shape)
		{
		case UnitTable::FInsigniaLayer::EShape::Triangle: L.Of = NationKit::Layer::Shape::Triangle; break;
		case UnitTable::FInsigniaLayer::EShape::Star: L.Of = NationKit::Layer::Shape::Star; break;
		case UnitTable::FInsigniaLayer::EShape::Bar: L.Of = NationKit::Layer::Shape::Bar; break;
		default: L.Of = NationKit::Layer::Shape::Ring; break;
		}
		L.Colour = Packed(Each.Colour);
		L.Inner = Each.Inner;
		L.Outer = Each.Outer;
		L.Turn = Each.Turn;
		L.Points = Each.Points;
		L.Across0 = Each.Across0;
		L.Across1 = Each.Across1;
		L.Up0 = Each.Up0;
		L.Up1 = Each.Up1;
		Out.push_back(L);
	}
	return Out.empty() ? NationKit::HandDrawn(TCHAR_TO_UTF8(*Tag)) : Out;
}

NationKit::Coat OwnMachines::CoatOf(const FString& Tag)
{
	NationKit::Coat Out;
	FLinearColor Paint;
	if (UnitTable::Paint(Tag, Paint))
	{
		Out.bPaint = true;
		Out.Paint = Packed(Paint);
		FLinearColor Second;
		if (UnitTable::Paint2(Tag, Second))
		{
			Out.bSecond = true;
			Out.Second = Packed(Second);
		}
	}
	Out.Mark = EmblemOf(Tag);
	return Out;
}
