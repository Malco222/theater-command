#include "Battle/LandSoldiers.h"

#include "Battle/LandMenCrouch.h"
#include "Battle/LandMenTrench.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Tasks/Task.h"

namespace
{
	std::string Bytes8(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		return std::string(Utf8.Get(), static_cast<size_t>(Utf8.Length()));
	}

	/** A file's text as its bytes stand: these are plain UTF-8, and reading 10 MB of numbers into Unreal's two-byte letters
	 * and back again was a sixth of the work. A file in two-byte letters still goes that way round. */
	bool TextOf(const FString& Path, std::string& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			return false;
		}
		int32 From = 0;
		if (Bytes.Num() >= 2 && ((Bytes[0] == 0xFF && Bytes[1] == 0xFE) || (Bytes[0] == 0xFE && Bytes[1] == 0xFF)))
		{
			FString Wide;
			FFileHelper::BufferToString(Wide, Bytes.GetData(), Bytes.Num());
			Out = Bytes8(Wide);
			return true;
		}
		if (Bytes.Num() >= 3 && Bytes[0] == 0xEF && Bytes[1] == 0xBB && Bytes[2] == 0xBF)
		{
			From = 3;
		}
		Out.assign(reinterpret_cast<const char*>(Bytes.GetData()) + From, static_cast<size_t>(Bytes.Num() - From));
		return true;
	}

	FString Folder()
	{
		return FPaths::ProjectContentDir() / TEXT("Models/Soldiers");
	}
}

TSet<FString> LandSoldiers::FilesOf(const LandFeed::Recording& Rec, const LandMen::Crowd& Rows, bool bSectionGunners)
{
	const auto Wide = [](const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); };
	const auto Has = [In = Folder()](const FString& Army) { return FPaths::FileExists(In / (TEXT("soldier_") + Army + TEXT(".json"))); };
	TSet<FString> Armies;
	for (const LandFeed::SideInfo& Side : Rec.Sides)
	{
		Armies.Add(Wide(Side.Nat));
		if (!Side.StandIn.empty())
		{
			Armies.Add(Wide(Side.StandIn));
		}
		if (!Side.Army.empty())
		{
			Armies.Add(Wide(Side.Army));
		}
		// (an army with no file of its own: its row's stand-in, and the Pole's body behind it)
		for (const std::string& Own : { Side.Nat, Side.Army })
		{
			if (Own.empty() || Has(Wide(Own)))
			{
				continue;
			}
			const std::string Row = Rows.StandInOf(Own);
			if (!Row.empty())
			{
				Armies.Add(Wide(Row));
			}
			Armies.Add(TEXT("POL"));
		}
	}
	// (each army's dress for the front and the season where it is made, read only where the battle needs it: the
	// Italian's sahariana in the desert, the Soviet's winter dress and snow suit from November to March; LandMen picks)
	{
		const std::string& Date = Rec.Date;
		static const char* const Winter[] = { "January", "February", "March", "November", "December" };
		// (The front door's mends, one season for the whole world: south of the equator the winter is May to
		// September, as LandMen counts it there: no winter dress in New Guinea's December.)
		static const char* const SouthWinter[] = { "May", "June", "July", "August", "September" };
		const bool bSouthWinter = Rec.Weather.Lat < 0.0;
		bool bWinter = false;
		for (const char* W : Winter)
		{
			bWinter = bWinter || (!bSouthWinter && Date.find(W) != std::string::npos);
		}
		for (const char* W : SouthWinter)
		{
			bWinter = bWinter || (bSouthWinter && Date.find(W) != std::string::npos);
		}
		const bool bDesert = Rec.Weather.Lat < 36.0 && Rec.Weather.Lon > -18.0 && Rec.Weather.Lon < 40.0;
		for (const FString& Army : TArray<FString>(Armies.Array()))
		{
			if (bDesert)
			{
				Armies.Add(Army + TEXT("_desert"));
			}
			if (bWinter)
			{
				// (the snow suit only where there is no winter dress: LandMen picks the winter dress first)
				const FString Dress = Army + TEXT("_winter");
				Armies.Add(Has(Dress) ? Dress : Army + TEXT("_snow"));
			}
		}
	}
	// (and each army's files for its other men where it has them: the American's BAR gunner, squad leader, bazooka
	// gunner and his loader, soldier_USA_bar, _nco, _bazooka and _loader; a file not made yet is passed over in Read)
	// (and the tank commanders' files, soldier_USA_tanker and soldier_GER_panzer: ridden on their tanks, MakeRiders)
	static const TCHAR* const OtherMen[] = { TEXT("_bar"), TEXT("_nco"), TEXT("_smg"), TEXT("_bazooka"), TEXT("_loader"), TEXT("_radio"), TEXT("_tanker"), TEXT("_panzer") };
	// (release 2, -TheaterLandTrial=gunners; Brian, 25 November 2026: "such as the German MG 42": each army's section
	// machine gunner with his section's own gun where the soldiers thread has made him, soldier_<ARMY>_lmg, and the
	// earlier gun's man, _lmg34: the German's MG 42 and MG 34. LandMen draws a section's gunner from them where they
	// are read; off, they are not read and he is the rifleman he was.)
	static const TCHAR* const SectionGunners[] = { TEXT("_lmg"), TEXT("_lmg34") };
	for (const FString& Army : TArray<FString>(Armies.Array()))
	{
		for (const TCHAR* Suffix : OtherMen)
		{
			Armies.Add(Army + Suffix);
		}
		if (bSectionGunners)
		{
			for (const TCHAR* Suffix : SectionGunners)
			{
				Armies.Add(Army + Suffix);
			}
		}
	}
	return Armies;
}

LandSoldiers::FMan LandSoldiers::Read(const FString& Army, const FHow& How)
{
	FMan Out;
	const FString Name = TEXT("soldier_") + Army + TEXT(".json"), In = Folder(), Cloth = In / TEXT("Cloth") / Name;
	// (an army dressed in cloth is dressed on its usual file's body, so its detailed one is left alone)
	Out.bDress = How.bCloth && (How.bWinterCloth || !Army.EndsWith(TEXT("_winter"))) && FPaths::FileExists(Cloth);
	std::string Text;
	const auto Made = [&How, &Out, &Text](std::string& Why)
	{
		auto One = std::make_shared<LandMen::Soldier>();
		if (!One->Load(Text, Why, How.bWorn))
		{
			return false;
		}
		Out.bCrouch = How.bCrouch && LandMen::CrouchLow(*One);
		Out.bTrench = How.bTrench && LandMen::StandTo(*One);
		Out.File = std::move(One);
		return true;
	};
	if (How.bDetail && !Out.bDress && TextOf(In / TEXT("Detail") / Name, Text))
	{
		Out.bDetail = Made(Out.DetailWrong);
		Out.bDetailWrong = !Out.bDetail;
		if (Out.bDetail)
		{
			return Out;
		}
	}
	if (!TextOf(In / Name, Text))
	{
		return Out;
	}
	Out.bWrong = !Made(Out.Wrong);
	if (Out.bWrong || !Out.bDress)
	{
		return Out;
	}
	Out.DressWrong = "the file could not be read";
	Out.bDressWrong = !TextOf(Cloth, Text) || !Out.File->Dress(Text, Out.DressWrong);
	return Out;
}

LandSoldiers::FTwin LandSoldiers::ReadTwin(const FString& Army, const FHow& How, const LandMen::Soldier& Own, bool bDetail)
{
	FTwin Out;
	const FString Name = TEXT("soldier_") + Army + TEXT("_gore.json"), In = Folder();
	std::string Text;
	if (!TextOf((bDetail ? In / TEXT("Detail") : In) / Name, Text))
	{
		return Out;
	}
	Out.File = std::make_shared<LandMen::Soldier>();
	Out.bRead = Out.File->Load(Text, Out.Wrong, How.bWorn);
	// (dressed as his file's men are, with sleeves and trouser legs that tear)
	if (Out.bRead && How.bTorn && Own.Dressed)
	{
		Out.TornWrong = "the file could not be read";
		Out.bTorn = TextOf(In / TEXT("Cloth") / Name, Text) && Out.File->DressTorn(Own, Text, Out.TornWrong);
		Out.bTornWrong = !Out.bTorn;
	}
	return Out;
}

struct LandSoldiers::FAhead::FOne
{
	FString Army;
	TUniquePtr<FMan> Man;
	TUniquePtr<FTwin> Twin;
	double Seconds = 0.0;
	UE::Tasks::TTask<void> Task;
};

LandSoldiers::FAhead::FAhead(const TSet<FString>& Armies, const FHow& InHow)
	: How(InHow)
{
	All.Reserve(Armies.Num());
	for (const FString& Army : Armies)
	{
		const TUniquePtr<FOne>& One = All.Add_GetRef(MakeUnique<FOne>());
		One->Army = Army;
		ByArmy.Add(Army, One.Get());
	}
	for (const TUniquePtr<FOne>& One : All)
	{
		One->Task = UE::Tasks::Launch(TEXT("Land battle: a soldier's file"), [To = One.Get(), As = How]()
		{
			const double From = FPlatformTime::Seconds();
			To->Man = MakeUnique<FMan>(LandSoldiers::Read(To->Army, As));
			if (As.bGore && To->Man->File)
			{
				To->Twin = MakeUnique<FTwin>(LandSoldiers::ReadTwin(To->Army, As, *To->Man->File, To->Man->bDetail));
			}
			To->Seconds = FPlatformTime::Seconds() - From;
		});
	}
}

LandSoldiers::FAhead::~FAhead()
{
	Wait();
}

void LandSoldiers::FAhead::Wait()
{
	const double From = FPlatformTime::Seconds();
	for (const TUniquePtr<FOne>& One : All)
	{
		One->Task.Wait(); // (one that no worker has begun is done here)
	}
	WaitedSeconds += FPlatformTime::Seconds() - From;
}

TUniquePtr<LandSoldiers::FMan> LandSoldiers::FAhead::Man(const FString& Army)
{
	FOne* const* One = ByArmy.Find(Army);
	return One ? MoveTemp((*One)->Man) : nullptr;
}

TUniquePtr<LandSoldiers::FTwin> LandSoldiers::FAhead::Twin(const FString& Army)
{
	FOne* const* One = ByArmy.Find(Army);
	return One ? MoveTemp((*One)->Twin) : nullptr;
}

int32 LandSoldiers::FAhead::Files() const
{
	int32 Count = 0;
	for (const TUniquePtr<FOne>& One : All)
	{
		Count += One->Man && One->Man->File ? 1 : 0;
	}
	return Count;
}

double LandSoldiers::FAhead::Seconds() const
{
	double Sum = 0.0;
	for (const TUniquePtr<FOne>& One : All)
	{
		Sum += One->Seconds;
	}
	return Sum;
}
