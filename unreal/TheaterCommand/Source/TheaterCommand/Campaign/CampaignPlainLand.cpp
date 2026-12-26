#include "Campaign/CampaignMapActor.h"

#include "Campaign/CampaignGround.h"
#include "Campaign/PlainLand.h"
#include "Campaign/TheaterSpeed.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "TheaterCommand.h"

/**
 * The campaign map's land in the leanest form of its paint that fits each sheet (waste, 26 December 2026; tc.Speed.PlainLand,
 * 0 as it comes; Campaign/PlainLand.h tells what the forms are and what each may be laid on).
 *
 * The map makes its sheets and paints their pictures as before, in M_Land. When the switch is on, each sheet's paint is then
 * made again on the form that fits it, with every number and picture it had been told, and takes the old one's place: from
 * then on what the map tells LandMaterial, WorldLandMaterial or a fine sheet's LandPaint goes to the new one. (A number that a
 * form has no use for is kept by it and does nothing, and is there again when the switch goes back to 0.)
 */

UMaterialInterface* ACampaignMapActor::WholeLand() const
{
	return WholeLandPaint ? WholeLandPaint.Get() : LandMaterial ? LandMaterial->Parent.Get() : nullptr;
}

UMaterialInterface* ACampaignMapActor::PlainLandForm(PlainLand::EForm Form)
{
	if (Form == PlainLand::EForm::Whole)
	{
		return WholeLand();
	}
	const FString Name(PlainLand::NameOf(Form));
	TObjectPtr<UMaterialInterface>& Kept = PlainLandForms.FindOrAdd(FName(*Name));
	if (!Kept)
	{
		Kept = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Materials/%s.%s"), *Name, *Name));
	}
	return Kept;
}

UMaterialInstanceDynamic* ACampaignMapActor::LaidIn(FLandSheet& Laid, UMaterialInstanceDynamic* Worn, PlainLand::EForm Form)
{
	UMaterialInterface* Wanted = PlainLandForm(Form);
	if (!Wanted)
	{
		if (!bPlainLandMissingSaid)
		{
			bPlainLandMissingSaid = true;
			UE_LOG(LogTheater, Warning, TEXT("Land: tc.Speed.PlainLand is on, but %s is missing (run Tools/build_content.sh to make it). The land keeps its whole paint, M_Land."), ANSI_TO_TCHAR(PlainLand::NameOf(Form)));
		}
		Wanted = WholeLand();
	}
	if (!Worn || !Wanted || Worn->Parent == Wanted)
	{
		return Worn;
	}
	UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Wanted, this);
	Made->CopyParameterOverrides(Worn);
	Laid.Material = Made;
	for (const auto& Tile : Laid.Tiles)
	{
		if (Tile.Value)
		{
			Tile.Value->SetMaterial(0, Made);
		}
	}
	return Made;
}

PlainLand::EForm ACampaignMapActor::PlainLandFit(const FCampaignGround& Painted) const
{
	// (Where the film look is not worn a blue country beyond Europe is marked in its ground's pictures, and the paint lays wheat
	// beside the blue. Ground that changes hands is marked as it does, so no look at the pictures of now would do.)
	if (PlainLandShown <= 0 || FCampaignGround::MarksCool() || Painted.Lie.Num() == 0)
	{
		return PlainLand::EForm::Whole;
	}
	return PlainLand::HasSquares(Painted.Lie.GetData(), Painted.Lie.Num()) ? PlainLand::EForm::Wide : PlainLand::EForm::Plots;
}

PlainLand::EForm ACampaignMapActor::PlainLandFitHome(FString& Why) const
{
	const PlainLand::EForm Else = PlainLandFit(Paint);
	if (Else != PlainLand::EForm::Plots)
	{
		Why = PlainLandShown <= 0 ? TEXT("the switch is at 0") : FCampaignGround::MarksCool() ? TEXT("the film look is not worn") : TEXT("square fields are painted on it");
		return Else;
	}
	auto Number = [this](const TCHAR* Name) { return LandMaterial->K2_GetScalarParameterValue(FName(Name)); };
	const FLinearColor Shake = LandMaterial->K2_GetVectorParameterValue(TEXT("ReliefJitter"));
	if (!bTrueFields)
	{
		Why = TEXT("its fields are the quilt, with hedges drawn (tc.Map.TrueFields)");
	}
	else if (LandMaterial->K2_GetTextureParameterValue(TEXT("Wet")) != NoWatersPicture.Get() || LandMaterial->K2_GetTextureParameterValue(TEXT("WetInk")) != NoWatersPicture.Get())
	{
		Why = TEXT("waters are painted on it");
	}
	else if (Paint.Ground.Num() != Paint.Lie.Num() || Paint.Lie.Num() != Paint.NX * Paint.NY || !PlainLand::HasEuropesCanopy(Paint.Lie.GetData(), Paint.Ground.GetData(), Paint.NX, Paint.NY))
	{
		Why = TEXT("some of its woods have another canopy than Europe's");
	}
	else if (Shake.R != 0.0f || Shake.G != 0.0f || Shake.B != 0.0f || Shake.A != 0.0f || Number(TEXT("WoodsFringe")) != 0.0f || Number(TEXT("PlotEdge")) != 0.0f
		|| Number(TEXT("FieldBond")) != 0.0f)
	{
		Why = TEXT("its paint was told a number that is nought on Europe's sheet");
	}
	else
	{
		return PlainLand::EForm::Home;
	}
	return Else;
}

void ACampaignMapActor::LayPlainLand()
{
	const int32 Asked = LandMaterial ? FMath::Max(TheaterSpeed::PlainLand(), 0) : 0;
	if (Asked == PlainLandShown)
	{
		return;
	}
	WholeLandPaint = WholeLand();
	PlainLandShown = Asked;
	FString Why;
	const PlainLand::EForm Home = PlainLandFitHome(Why);
	LandMaterial = LaidIn(HomeLand, LandMaterial, Home);
	FString Said = FString::Printf(TEXT("Europe's sheet in %s"), *GetNameSafe(LandMaterial->Parent));
	if (Asked > 0 && Home != PlainLand::EForm::Home)
	{
		Said += FString::Printf(TEXT(" (not in M_PlainLandHome: %s)"), *Why);
	}
	if (WorldLandMaterial)
	{
		WorldLandMaterial = LaidIn(WorldLand, WorldLandMaterial, PlainLandFit(WorldPaint));
		Said += FString::Printf(TEXT(", the world's in %s"), *GetNameSafe(WorldLandMaterial->Parent));
	}
	int32 Sheets = 0;
	for (const auto& Pair : FineSheets)
	{
		if (Pair.Value->bDressed)
		{
			LayPlainLand(*Pair.Value);
			++Sheets;
		}
	}
	UE_LOG(LogTheater, Log, TEXT("Land: its paint without the parts that never show (tc.Speed.PlainLand %d): %s, %d fine sheets each in its own form."), Asked, *Said, Sheets);
}

void ACampaignMapActor::LayPlainLand(FFineSheet& Sheet)
{
	UMaterialInstanceDynamic* Was = Sheet.LandPaint;
	Sheet.LandPaint = LaidIn(Sheet.Land, Was, PlainLandFit(Sheet.Paint));
	if (Sheet.LandPaint != Was)
	{
		Sheet.Kept.Remove(Was);
		FineKeep.Remove(Was);
		Sheet.Kept.Add(Sheet.LandPaint);
		FineKeep.Add(Sheet.LandPaint);
	}
}
