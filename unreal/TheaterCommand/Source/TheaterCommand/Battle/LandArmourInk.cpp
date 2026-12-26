#include "Battle/LandArmourInk.h"

#include "Engine/Texture2D.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TextureResource.h"
#include "TheaterCommand.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#include <cstring>

namespace LandArmourInkParts
{
	/** A picture of plain numbers with its smaller copies, the biggest first (r, g, b, a a spot). Null: it could not be made. */
	static UTexture2D* PictureOf(int32 Size, const std::vector<std::vector<uint8_t>>& Copies)
	{
		// (named, or a second picture made in the same frame could be taken for the first)
		UTexture2D* Made = Size > 0 && !Copies.empty()
			? UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("LandFarSheet"))) : nullptr;
		if (!Made || !Made->GetPlatformData() || Made->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Made->SRGB = false;
		Made->Filter = TF_Trilinear;
		Made->AddressX = TA_Clamp;
		Made->AddressY = TA_Clamp;
		Made->NeverStream = true;
		for (int32 K = 0; K < static_cast<int32>(Copies.size()); ++K)
		{
			const int32 Wide = FMath::Max(Size >> K, 1);
			const std::vector<uint8_t>& From = Copies[static_cast<size_t>(K)];
			const int64 Bytes = static_cast<int64>(Wide) * Wide * 4;
			if (static_cast<int64>(From.size()) != Bytes)
			{
				return nullptr;
			}
			if (K > 0)
			{
				Made->GetPlatformData()->Mips.Add(new FTexture2DMipMap(Wide, Wide, 1));
			}
			FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[K];
			Mip.BulkData.Lock(LOCK_READ_WRITE);
			uint8* To = static_cast<uint8*>(Mip.BulkData.Realloc(Bytes));
			for (int64 I = 0; I < Bytes; I += 4)
			{
				const uint8_t* Four = From.data() + I;
				To[I] = Four[2];
				To[I + 1] = Four[1];
				To[I + 2] = Four[0];
				To[I + 3] = Four[3];
			}
			Mip.BulkData.Unlock();
		}
		Made->UpdateResource();
		return Made;
	}
}

FLandArmourInk::FLandArmourInk(UObject* InOuter, TArray<TObjectPtr<UObject>>& InKeep, bool bInFar)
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
	if (Made && bInFar)
	{
		UMaterialInterface* Far = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Campaign/Materials/M_LandFarArmour.M_LandFarArmour"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		FarParent = Far;
		if (Far)
		{
			Keep->Add(Far);
			WhoCells.Init(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), WhoWide * WhoLines);
		}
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

bool FLandArmourInk::FarSkinOf(const std::string& ModelFile, std::string& OutBytes) const
{
	// ("TCFAR1", two empty bytes, how long the rest is unpacked, and the rest packed: Tools/land_armour/far.py)
	constexpr int32 Head = 12;
	constexpr uint32 Most = 16u << 20;
	TArray<uint8> Packed;
	if (!FarParent.IsValid() || !FFileHelper::LoadFileToArray(Packed, *(Folder / (FString(UTF8_TO_TCHAR(ModelFile.c_str())) + TEXT(".far"))), FILEREAD_Silent)
		|| Packed.Num() <= Head || std::memcmp(Packed.GetData(), "TCFAR1\0\0", 8) != 0)
	{
		return false;
	}
	uint32 Long = 0;
	std::memcpy(&Long, Packed.GetData() + 8, sizeof(Long));
	if (Long == 0 || Long > Most)
	{
		return false;
	}
	OutBytes.resize(Long);
	if (!FCompression::UncompressMemory(NAME_Zlib, OutBytes.data(), static_cast<int32>(Long), Packed.GetData() + Head, Packed.Num() - Head))
	{
		OutBytes.clear();
		return false;
	}
	return true;
}

UMaterialInstanceDynamic* FLandArmourInk::FarInkFor(const LandKit::Model& Model, UMaterialInstanceDynamic* Steel)
{
	if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Known = FarInks.Find(&Model))
	{
		return Known->Get();
	}
	if (!FarParent.IsValid() || !Outer.IsValid() || Model.Flat.Empty())
	{
		return nullptr;
	}
	const double Began = FPlatformTime::Seconds();
	UTexture2D* Table = Who.Get();
	if (!Table)
	{
		Table = UTexture2D::CreateTransient(WhoWide, WhoLines, PF_A32B32G32R32F, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("LandFarWho")));
		if (!Table || !Table->GetPlatformData() || Table->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Table->SRGB = false;
		Table->Filter = TF_Nearest;
		Table->AddressX = TA_Clamp;
		Table->AddressY = TA_Clamp;
		Table->NeverStream = true;
		FTexture2DMipMap& Mip = Table->GetPlatformData()->Mips[0];
		const int64 Bytes = static_cast<int64>(WhoCells.Num()) * static_cast<int64>(sizeof(FLinearColor));
		Mip.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Mip.BulkData.Realloc(Bytes), WhoCells.GetData(), Bytes);
		Mip.BulkData.Unlock();
		Table->UpdateResource();
		Keep->Add(Table);
		Who = Table;
	}
	std::vector<std::vector<uint8_t>> Copies[3];
	LandArmour::FarPictures(Model, Copies);
	const TCHAR* const Names[3] = { TEXT("FarPaint"), TEXT("FarDirt"), TEXT("FarLean") };
	UTexture2D* Pictures[3] = { nullptr, nullptr, nullptr };
	for (int32 K = 0; K < 3; ++K)
	{
		Pictures[K] = LandArmourInkParts::PictureOf(Model.Flat.Size, Copies[K]);
		if (!Pictures[K])
		{
			return nullptr;
		}
	}
	UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(FarParent.Get(), Outer.Get());
	if (!Made)
	{
		return nullptr;
	}
	for (int32 K = 0; K < 3; ++K)
	{
		Keep->Add(Pictures[K]);
		Made->SetTextureParameterValue(Names[K], Pictures[K]);
		for (const std::vector<uint8_t>& Copy : Copies[K])
		{
			FarBytes += static_cast<int64>(Copy.size());
		}
	}
	Made->SetTextureParameterValue(TEXT("ArmourWho"), Table);
	Made->SetScalarParameterValue(TEXT("FarWide"), static_cast<float>(Model.Flat.Size));
	Made->SetVectorParameterValue(TEXT("BurntColour"), FLinearColor(Model.BurntColour[0] / 255.0f, Model.BurntColour[1] / 255.0f, Model.BurntColour[2] / 255.0f, 1.0f));
	Made->SetScalarParameterValue(TEXT("BurntByPoint"), Model.bBurntCoat ? 1.0f : 0.0f);
	Made->SetVectorParameterValue(TEXT("Soil"), FLinearColor(static_cast<float>(On.Soil[0]), static_cast<float>(On.Soil[1]), static_cast<float>(On.Soil[2]), 1.0f));
	Made->SetScalarParameterValue(TEXT("Rain"), static_cast<float>(On.Wet));
	Made->SetScalarParameterValue(TEXT("Snow"), static_cast<float>(On.Snow));
	if (Steel)
	{
		Made->SetScalarParameterValue(TEXT("TopLight"), Steel->K2_GetScalarParameterValue(TEXT("TopLight")));
	}
	Keep->Add(Made);
	FarInks.Add(&Model, Made);
	FarMs += (FPlatformTime::Seconds() - Began) * 1000.0;
	return Made;
}

void FLandArmourInk::KnowFar(int32 Vehicle, const LandKit::Model& Model, uint32 Seed)
{
	if (WhoCells.IsEmpty() || Vehicle < 0)
	{
		return;
	}
	const LandArmour::Own Own = LandArmour::OwnOf(Seed, Model.Kind, On);
	const int32 At = (Vehicle % WhoLines) * WhoWide;
	int32 K = 0;
	for (const float* Four : { Own.Mine, Own.Also, Own.Shift })
	{
		WhoCells[At + K++] = FLinearColor(Four[0], Four[1], Four[2], Four[3]);
	}
	bWhoChanged = true;
}

void FLandArmourInk::SendFar()
{
	UTexture2D* Table = Who.Get();
	if (!bWhoChanged || !Table || !Table->GetResource())
	{
		return;
	}
	bWhoChanged = false;
	const SIZE_T Bytes = static_cast<SIZE_T>(WhoCells.Num()) * sizeof(FLinearColor);
	uint8* Copy = static_cast<uint8*>(FMemory::Malloc(Bytes));
	FMemory::Memcpy(Copy, WhoCells.GetData(), Bytes);
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, WhoWide, WhoLines);
	Table->UpdateTextureRegions(0, 1, Region, WhoWide * sizeof(FLinearColor), sizeof(FLinearColor), Copy,
		[](uint8* Data, const FUpdateTextureRegion2D* Regions)
		{
			FMemory::Free(Data);
			delete Regions;
		});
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
	Inks.Reset(); // (the far pieces' go by the models, which the battle keeps)
	Loads.clear();
	Racks.clear();
	Things = Points = 0;
	GearMs = 0.0;
}

FString FLandArmourInk::Told() const
{
	return FString::Printf(TEXT("%d vehicles, %d things strapped on (%d points, found room for in %.0f ms); soil %.3f, %.3f, %.3f (linear), rain %.2f, snow %.2f%s%s"),
		Inks.Num(), Things, Points, GearMs, On.Soil[0], On.Soil[1], On.Soil[2], On.Wet, On.Snow, On.bDesert ? TEXT(", sand") : TEXT(""),
		FarParent.IsValid() ? *FString::Printf(TEXT("; far off too (farworn): %d models' far sheets, %.1f MB, handed over in %.0f ms"), FarInks.Num(), static_cast<double>(FarBytes) / 1048576.0, FarMs) : TEXT(""));
}
