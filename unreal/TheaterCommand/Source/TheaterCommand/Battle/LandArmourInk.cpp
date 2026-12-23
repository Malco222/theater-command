#include "Battle/LandArmourInk.h"

#include "Engine/Texture2D.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TheaterCommand.h"
#include "UObject/UObjectGlobals.h"

FLandArmourInk::FLandArmourInk(UObject* InOuter, TArray<TObjectPtr<UObject>>& InKeep)
	: Outer(InOuter)
	, Keep(&InKeep)
	, Folder(FPaths::ProjectContentDir() / TEXT("Models/Battle/Skin"))
{
	UMaterialInterface* Made = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_LandArmour.M_LandArmour"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	Parent = Made;
	if (Made)
	{
		Keep->Add(Made);
	}
	bGear = !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoGear"));
}

UTexture2D* FLandArmourInk::SheetOf(const std::string& ModelFile)
{
	const FString Asset = FString(TEXT("T_Armour_")) + UTF8_TO_TCHAR(ModelFile.c_str());
	return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Campaign/Textures/Armour/%s.%s"), *Asset, *Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
}

bool FLandArmourInk::SkinOf(const std::string& ModelFile, std::string& OutBytes) const
{
	if (!Parent.IsValid())
	{
		return false;
	}
	UTexture2D* Sheet = SheetOf(ModelFile);
	TArray<uint8> Bytes;
	if (!Sheet || !FFileHelper::LoadFileToArray(Bytes, *(Folder / (FString(UTF8_TO_TCHAR(ModelFile.c_str())) + TEXT(".skin"))), FILEREAD_Silent) || Bytes.Num() == 0)
	{
		UE_LOG(LogTheater, Display, TEXT("Land battle: no worn skin for %s (%s): drawn as before"), UTF8_TO_TCHAR(ModelFile.c_str()), Sheet ? TEXT("no .skin file") : TEXT("no sheet in the game"));
		return false;
	}
	Keep->AddUnique(Sheet);
	Given.Add(UTF8_TO_TCHAR(ModelFile.c_str()));
	OutBytes.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
	return true;
}

UMaterialInterface* FLandArmourInk::InkFor(int32 Vehicle, const LandKit::Model& Model, uint32 Seed, UMaterialInstanceDynamic* Steel)
{
	if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Known = Inks.Find(Vehicle))
	{
		return Known->Get();
	}
	UTexture2D* Sheet = Model.bSkin ? SheetOf(Model.File) : nullptr;
	UMaterialInstanceDynamic* Made = Sheet && Parent.IsValid() && Outer.IsValid() ? UMaterialInstanceDynamic::Create(Parent.Get(), Outer.Get()) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	const LandArmour::Own Own = LandArmour::OwnOf(Seed, Model.Kind, On);
	const auto Four = [](const float (&V)[4]) { return FLinearColor(V[0], V[1], V[2], V[3]); };
	Made->SetTextureParameterValue(TEXT("ArmourSheet"), Sheet);
	Made->SetVectorParameterValue(TEXT("ArmourMine"), Four(Own.Mine));
	Made->SetVectorParameterValue(TEXT("ArmourAlso"), Four(Own.Also));
	Made->SetVectorParameterValue(TEXT("ArmourShift"), Four(Own.Shift));
	Made->SetVectorParameterValue(TEXT("Soil"), FLinearColor(static_cast<float>(On.Soil[0]), static_cast<float>(On.Soil[1]), static_cast<float>(On.Soil[2]), 1.0f));
	Made->SetScalarParameterValue(TEXT("Rain"), static_cast<float>(On.Wet));
	Made->SetScalarParameterValue(TEXT("Snow"), static_cast<float>(On.Snow));
	if (Steel)
	{
		Made->SetScalarParameterValue(TEXT("TopLight"), Steel->K2_GetScalarParameterValue(TEXT("TopLight")));
	}
	Keep->Add(Made);
	Inks.Add(Vehicle, Made);
	return Made;
}

const std::vector<LandGear::Load>& FLandArmourInk::LoadOf(int32 Vehicle, const LandKit::Model& Model, uint32 Seed)
{
	const auto Known = Loads.find(Vehicle);
	if (Known != Loads.end())
	{
		return Known->second;
	}
	std::vector<LandGear::Load>& Mine = Loads[Vehicle];
	if (!bGear || !Model.bSkin)
	{
		return Mine;
	}
	const double Began = FPlatformTime::Seconds();
	std::unique_ptr<LandGear::Rack>& Rack = Racks[&Model];
	if (!Rack)
	{
		Rack = std::make_unique<LandGear::Rack>(Model);
	}
	std::vector<LandGear::Thing> Carried;
	Rack->Pack(Seed, Model.Dressed.Nation, Mine, &Carried);
	Things += static_cast<int32>(Carried.size());
	for (const LandGear::Load& L : Mine)
	{
		Points += static_cast<int32>(L.Mesh.Count());
	}
	GearMs += (FPlatformTime::Seconds() - Began) * 1000.0;
	return Mine;
}

void FLandArmourInk::SayUnfit(const LandKit::Model& Model)
{
	const FString File = UTF8_TO_TCHAR(Model.File.c_str());
	if (!Model.bSkin && Given.Remove(File) > 0)
	{
		UE_LOG(LogTheater, Warning, TEXT("Land battle: %s's worn skin does not fit her model (run Tools/land_armour/unwrap.py %s): drawn as before"), *File, *File);
	}
}

void FLandArmourInk::Afresh()
{
	Inks.Reset();
	Loads.clear();
	Racks.clear();
	Things = Points = 0;
	GearMs = 0.0;
}

FString FLandArmourInk::Told() const
{
	return FString::Printf(TEXT("%d vehicles, %d things strapped on (%d points, found room for in %.0f ms); soil %.3f, %.3f, %.3f (linear), rain %.2f, snow %.2f%s"),
		Inks.Num(), Things, Points, GearMs, On.Soil[0], On.Soil[1], On.Soil[2], On.Wet, On.Snow, On.bDesert ? TEXT(", sand") : TEXT(""));
}
