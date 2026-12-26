#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignCardGround.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/CampaignUnitTable.h"
#include "Campaign/OwnMachines.h"
#include "Campaign/TheaterSpeed.h"
#include "Battle/AirGlass.h"
#include "Battle/AirGrit.h"
#include "Battle/AirHull.h"
#include "Battle/AirHullKinds.h"
#include "Battle/LandArmourSkin.h"
#include "Battle/NationKit.h"
#include "Battle/UnitCard.h"
#include "TheaterCommand.h"
#include "Async/Async.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "ShaderCompiler.h"
#include "UObject/UObjectGlobals.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

#include <string>
#include <utility>
#include <vector>

/**
 * (Release 2; Brian, 24 December 2026, of the Greek tank and fighter on the BUILD screen's cards: "What are these? They look
 * old compared to our new onee".) The studio's pictures of tanks, lorries, guns and aircraft in the worn paint the battles
 * draw them in, behind tc.UI.WornCards.
 *
 * The battles have worn painted sheets since 23 December 2026: a vehicle M_LandArmour by her model's own sheet
 * (Battle/LandArmourInk), an aircraft M_AirHull, M_AirHullInk and M_AirGlass by hers (Battle/AirBattleSkins.inl). The cards'
 * studio went on photographing the campaign's miniature in one flat colour a point. Here the battle's own machine is put on
 * the studio's stage in its place, in the battle's own materials: Battle/UnitCard puts her together (plain C++, tested in the
 * cloud), this file gives it the files, makes her inks and stands her before the camera, framed as her miniature was. The
 * studio's lamp and lens are as they were. Nothing of the map reads any of it: no fog, no weather, no season.
 *
 * Her files are megabytes of text and her sheets megabytes of picture, so she is made aside: her sheets are loaded by the
 * engine's own loader, her model file is read ahead on the miniatures' quiet thread, she is put together on the engine's
 * pool, one at a time, and her pictures are taken again as she comes (RetakePortrait, one a frame). Until then, and for good
 * where a file or a sheet of hers is not in the build, her card has the flat picture it always had. A run that only takes
 * pictures (TheaterSpeed::PictureRun) makes her at once; a step run's step waits for her (AreBattlePortraitsComing).
 *
 * And a machine whose files have all been read is still not one to photograph (the Mac's pictures of 25 December 2026: China's
 * lorry, fighter and bomber and Hungary's lorries and gun pale grey on their cards, each among the first few pictures after a
 * new war's start, and right on others). The game runs from the editor's binary, which makes a sheet ready for the chip in the
 * background after it is loaded, and a material's shaders when it is first drawn; until then it draws a grey stand-in and says
 * nothing. A picture here is taken once and kept, so the stand-in was kept with it. So a paint is first tried in a picture that
 * nobody sees, and the cards' are taken when nothing of it is still to come (SettleWornCards); her flat picture stands till then.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarWornCards(
		TEXT("tc.UI.WornCards"), 0,
		TEXT("1 draws the pictures of tanks, lorries, guns and aircraft on the cards in the battles' worn paint: mud, rust, chipped edges, exhaust stains; 0: in flat colours, as before. Release 2; off as it comes."));

	/** Whether a word of the land battles' looks is on ("-TheaterLandTrial=", into which the ship list gathers its rows). */
	bool LandTried(const TCHAR* Word)
	{
		FString Words;
		FParse::Value(FCommandLine::Get(), TEXT("TheaterLandTrial="), Words, false);
		TArray<FString> Each;
		Words.Replace(TEXT(" "), TEXT("")).ParseIntoArray(Each, TEXT(","));
		return Each.ContainsByPredicate([Word](const FString& One) { return One.Equals(Word, ESearchCase::IgnoreCase) || One.Equals(TEXT("all"), ESearchCase::IgnoreCase); });
	}
}

bool ACampaignMapActor::IsWornCardStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterWornCards"));
	return bAsked || CVarWornCards.GetValueOnGameThread() != 0;
}

namespace WornStudio
{
	enum class EHow : uint8 { None, Vehicle, Plain, Aircraft };

	/** One surface of a machine as a procedural mesh takes it: the studio's axes (ahead is -X), a hundred units a metre. */
	struct FPart
	{
		UnitCard::Paint Of = UnitCard::Paint::Plain;
		TArray<FVector> Points, Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> Uv[4];
		TArray<FColor> Colours;
		TArray<FProcMeshTangent> Tangents;
	};

	struct FMade
	{
		bool bOk = false;
		FString Said;
		TArray<FPart> Parts;
		/** Her middle, how big she is, and what her picture is framed on, as StageModel has them of a miniature. */
		double Radius = 100.0;
		FVector Extent = FVector::ZeroVector;
		TArray<FVector> Framing;
		// What her inks are told
		EHow How = EHow::None;
		FString File, Tag;
		std::string BattleKind;
		uint32 Seed = 0;
		double Runs = 1.5;
		FLinearColor Tint = FLinearColor::White;
		/** How high her ground lies from her middle, and the mud close round her (Battle/CardGround); none for an aircraft. */
		double GroundZ = 0.0;
		CardGround::Sheet Under;
	};
	using FMadeRef = TSharedPtr<FMade, ESPMode::ThreadSafe>;

	struct FOrder
	{
		FString Model, File;
		FString Whose, Tag;         // (her country as the campaign writes it, and as the battles do)
		EHow How = EHow::None;
		uint32 Seed = 0;
		LandKit::Dress Dress;       // (a vehicle's: read from the game's tables on the game thread)
		bool bGear = true;          // (what her crew has strapped on her: "-TheaterLandNoGear" leaves it off, as in a battle)
		FMiniatureMesh Shape;       // (an aircraft's or a plain one's: the card's own miniature of her)
		FLinearColor Tint = FLinearColor::White;
		TArray<FString> Assets;     // (the packages of her materials and sheets)
		double Asked = 0.0;         // (when they were asked for; 0: not yet)
	};

	/** A machine whose paint may still have a stand-in in it, and what her trial pictures have shown. */
	struct FSettling
	{
		FString Model;
		double Since = 0.0;
		int32 Trials = 0, Quiet = 0;
		bool bShot = false, bSaw = false; // (a trial picture taken; something of her paint, or a shader, was still being made after it)
	};

	struct FStudio
	{
		TMap<FString, FMadeRef> Made; // (null: she cannot be had, and is not asked for again)
		TArray<FString> Kept;         // (the models of Made that hold a machine, the oldest first)
		TArray<FOrder> Queue;
		TMap<FString, TPair<EHow, FString>> Files;
		TFuture<void> Running;
		TSharedPtr<FMadeRef, ESPMode::ThreadSafe> RunningInto;
		FString RunningModel;
		bool bRunning = false;
		TArray<FSettling> Settling;
		bool bTrial = false; // (her trial picture is being taken: she is staged whether her paint is ready or not)

		void Settle(const FString& Model)
		{
			if (!Settling.ContainsByPredicate([&Model](const FSettling& Each) { return Each.Model == Model; }))
			{
				Settling.AddDefaulted_GetRef().Model = Model;
			}
		}
	};
	/** How many frames with nothing being made ready say that nothing more will be asked for (a shader is asked for as it is
	 * first drawn, a frame or two behind the game), and how long a paint is waited for, seconds: the first launch of a new
	 * build makes all of the game's shaders, which has taken four minutes. */
	constexpr int32 QuietFrames = 6;
	constexpr double SettleMost = 300.0;
	/** How many machines are kept put together (two to six megabytes each), and how many models' inks are held with their
	 * sheets: a card's small, large and turning pictures come one after another, and each asks for them. */
	constexpr int32 KeptMost = 8, HeldMost = 2;
	/** How long sheets and a model file are waited for, seconds, before they are read here and now: a loader that never says it
	 * is done must not hold a step run's picture for good. */
	constexpr double WaitMost = 20.0;
	/** An aircraft's points at most: finer than this and her next level is taken (a card is 552 pixels wide). */
	constexpr size_t PointsMost = 45000;
	const TCHAR* const Materials = TEXT("/Game/Campaign/Materials/");
	/** A vehicle without a sheet of her own reads the plain corner that every sheet has. */
	const TCHAR* const PlainSheet = TEXT("Sherman");

	FStudio& Studio()
	{
		static FStudio S;
		return S;
	}

	std::string Narrow(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		return std::string(Utf8.Get(), static_cast<size_t>(Utf8.Length()));
	}

	bool ReadBytes(const FString& Path, std::string& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent) || Bytes.Num() == 0)
		{
			return false;
		}
		Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num()));
		return true;
	}

	/** "-TheaterWornCardTone=armour,aircraft": the two paints lighter (over 1) or darker on the cards alone, for a run. */
	const FVector2f& Tone()
	{
		static const FVector2f Asked = []()
		{
			FVector2f Out(1.0f, 1.0f);
			FString Given;
			TArray<FString> Numbers;
			if (FParse::Value(FCommandLine::Get(), TEXT("TheaterWornCardTone="), Given, false) && Given.ParseIntoArray(Numbers, TEXT(",")) == 2)
			{
				Out = FVector2f(FMath::Clamp(FCString::Atof(*Numbers[0]), 0.2f, 3.0f), FMath::Clamp(FCString::Atof(*Numbers[1]), 0.2f, 3.0f));
			}
			return Out;
		}();
		return Asked;
	}

	FString ArmourSheet(const FString& File) { return FString(TEXT("/Game/Campaign/Textures/Armour/T_Armour_")) + File; }
	FString AirSheet(const FString& File, const char* Sheet, const char* What, const FString& Nation)
	{
		// (the new B-17's file lies in a folder; her sheets are named without it)
		return FString(TEXT("/Game/Campaign/Textures/Air/")) + UTF8_TO_TCHAR(AirHullKinds::SheetName(Narrow(FPaths::GetCleanFilename(File)), Sheet, What, Narrow(Nation)).c_str());
	}
	bool Has(const FString& Package) { return FPackageName::DoesPackageExist(Package); }

	/** An asset that Has it is there: held already as a rule, read here and now where not. */
	template <typename T>
	T* Load(const FString& Package)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package)), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Which of the battles' files a card's kind is drawn from, by what is in the build; None: her flat picture stays. */
	const TPair<EHow, FString>& FileFor(const FString& Kind)
	{
		FStudio& S = Studio();
		if (const TPair<EHow, FString>* Known = S.Files.Find(Kind))
		{
			return *Known;
		}
		TPair<EHow, FString> Out(EHow::None, FString());
		const FString Models = FPaths::ProjectContentDir() / TEXT("Models");
		// (a figure's, a town's or a target's name has other parts after the colon, and is never a file here)
		const bool bName = !Kind.IsEmpty() && !Kind.Contains(TEXT("/")) && !Kind.Contains(TEXT("."));
		if (bName && FMiniatureMesh::VehicleAloft(Kind) > 0.0)
		{
			// (the name in the rules, the aircraft the battles fly in its place close to: AirBattle's own choices)
			const bool bBare = Kind == TEXT("Mustang") && UnitTable::OneLook();
			for (const FString& File : { Kind == TEXT("B17") ? FString(TEXT("Hull/B17New")) : bBare ? FString(TEXT("MustangBare")) : FString(), Kind, FString(UTF8_TO_TCHAR(UnitCard::FineOf(Narrow(Kind)).c_str())) })
			{
				const bool bMay = File.StartsWith(TEXT("Hull/")) || AirHullKinds::MayWear(Narrow(File));
				const FString Pack = Models / TEXT("Hull") / (FPaths::GetCleanFilename(File) + TEXT(".hull"));
				if (!File.IsEmpty() && bMay && FPaths::FileExists(Pack) && FPaths::FileExists(Models / (File + TEXT(".json"))) && Has(AirSheet(File, "A", "Colour", FString())))
				{
					Out = TPair<EHow, FString>(EHow::Aircraft, File);
					break;
				}
			}
		}
		else if (bName && FPaths::FileExists(Models / TEXT("Battle/Skin") / (Kind + TEXT(".skin"))) && FPaths::FileExists(Models / TEXT("Battle") / (Kind + TEXT(".json")))
			&& Has(ArmourSheet(Kind)))
		{
			Out = TPair<EHow, FString>(EHow::Vehicle, Kind);
		}
		else if (bName && UnitCard::PlainInInk(Narrow(Kind)) && Has(ArmourSheet(PlainSheet)))
		{
			Out = TPair<EHow, FString>(EHow::Plain, Kind);
		}
		return S.Files.Add(Kind, Out);
	}

	bool MayWear(const FString& Model)
	{
		FString Kind = Model, Tag;
		Model.Split(TEXT(":"), &Kind, &Tag);
		return !Tag.Contains(TEXT(":")) && FileFor(Kind).Key != EHow::None;
	}

	/** The battle's army for a campaign tag where the two differ (as CampaignBattlePortraits.cpp has it). */
	FString ArmyOf(const FString& Tag)
	{
		return Tag == TEXT("JPN") ? FString(TEXT("JAP")) : Tag == TEXT("US") ? FString(TEXT("USA")) : Tag == TEXT("ENG") || Tag == TEXT("GBR") ? FString(TEXT("UK"))
			: Tag == TEXT("USSR") || Tag == TEXT("SU") || Tag == TEXT("RUS") ? FString(TEXT("SOV")) : Tag;
	}

	/** Everything the game's tables say of her, and what must be loaded. False, and why, where something is not in the build. */
	bool OrderFor(const FString& Model, FOrder& Out, FString& Why)
	{
		FString Kind = Model;
		Model.Split(TEXT(":"), &Kind, nullptr);
		const TPair<EHow, FString>& File = FileFor(Kind);
		Out.Model = Model;
		Out.How = File.Key;
		Out.File = File.Value;
		Out.Whose = FMiniatureMesh::VehicleNation(Model);
		Out.Tag = ArmyOf(Out.Whose);
		Out.Seed = HashCombine(GetTypeHash(Kind), GetTypeHash(Out.Tag));
		TArray<FString> Needs;
		if (Out.How == EHow::Aircraft)
		{
			Needs = { FString(Materials) + TEXT("M_AirHull"), FString(Materials) + TEXT("M_AirHullInk"), FString(Materials) + TEXT("M_AirGlass") };
			for (const char* What : { "Colour", "Normal", "Finish" })
			{
				Needs.Add(AirSheet(Out.File, "A", What, FString()));
				for (const FString& More : { AirSheet(Out.File, "B", What, FString()), AirSheet(Out.File, "A", What, Out.Tag), AirSheet(Out.File, "B", What, Out.Tag) })
				{
					if (Has(More))
					{
						Out.Assets.Add(More);
					}
				}
			}
		}
		else
		{
			Needs = { FString(Materials) + TEXT("M_LandArmour"), ArmourSheet(Out.How == EHow::Plain ? FString(PlainSheet) : Out.File) };
			Out.bGear = !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoGear"));
			// (dressed as the land battle dresses her: LandBattle.cpp, S.Armour->OwnCoat)
			const std::string Nation = Narrow(Out.Tag);
			Out.Dress.Nation = Nation;
			Out.Dress.Year = FMiniatureMesh::Year;
			Out.Dress.Month = 7;
			Out.Dress.bMarks = true;
			// (the battles' own rows: one coat all war, every nation's mark, marks at their real size; LandBattle.cpp, MakeArmour)
			Out.Dress.bAnyYear = LandTried(TEXT("anyyear")) && !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoAnyYear"));
			Out.Dress.bAllMarks = LandTried(TEXT("allmarks")) && !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoAllMarks"));
			Out.Dress.bRealMarks = LandTried(TEXT("realmarks")) && !FParse::Param(FCommandLine::Get(), TEXT("TheaterLandNoRealMarks"));
			if (!NationKit::HasOwnDress(Nation))
			{
				Out.Dress.Own = OwnMachines::CoatOf(Out.Whose);
				for (const std::string& Lent : NationKit::Tanks())
				{
					Out.Dress.bOwnMachine = Out.Dress.bOwnMachine || Lent == Narrow(Out.File);
				}
			}
		}
		for (const FString& Need : Needs)
		{
			if (!Has(Need))
			{
				Why = Need + TEXT(" is not in the build");
				return false;
			}
		}
		Out.Assets.Append(Needs);
		return true;
	}

	/** Her miniature, for what the battles' files do not have: an aircraft's marks and airscrews, all of a plain one. Game
	 * thread; her file has been read ahead (FMiniatureMesh::WarmFile). */
	bool ShapeFor(FOrder& Order, FString& Why)
	{
		if (Order.How == EHow::Vehicle)
		{
			return true;
		}
		const bool bMade = Order.How == EHow::Aircraft ? Order.Shape.Sculpted(Order.File, Order.Whose, FVector::ZeroVector, 100.0, 0.0) : Order.Shape.Vehicle(Order.Model, FVector::ZeroVector, 100.0, 0.0, true);
		if (!bMade || Order.Shape.Vertices.Num() == 0)
		{
			Why = TEXT("her miniature could not be made");
			return false;
		}
		if (Order.How == EHow::Aircraft && !Has(AirSheet(Order.File, "A", "Colour", Order.Tag)) && !Has(AirSheet(Order.File, "B", "Colour", Order.Tag)))
		{
			Order.Tint = FMiniatureMesh::OwnTint(Order.File, Order.Whose); // (one of the small countries' aircraft, in her country's paint)
		}
		return true;
	}

	/** The miniature of an order as UnitCard takes it: the file's own axes and metres, corners whose cross faces out. */
	UnitCard::Flat FlatOf(const FMiniatureMesh& Shape)
	{
		UnitCard::Flat Out;
		const size_t Points = static_cast<size_t>(Shape.Vertices.Num());
		Out.At.reserve(Points * 3);
		Out.Out.reserve(Points * 3);
		Out.Colour.reserve(Points * 4);
		for (int32 K = 0; K < Shape.Vertices.Num(); ++K)
		{
			const FVector &At = Shape.Vertices[K], &Way = Shape.Normals[K];
			const FColor& Paint = Shape.Colors[K];
			for (const double V : { At.X * -0.01, At.Y * -0.01, At.Z * 0.01 }) { Out.At.push_back(static_cast<float>(V)); }
			for (const double V : { -Way.X, -Way.Y, Way.Z }) { Out.Out.push_back(static_cast<float>(V)); }
			for (const uint8 V : { Paint.R, Paint.G, Paint.B, Paint.A }) { Out.Colour.push_back(V); }
		}
		Out.Corners.reserve(static_cast<size_t>(Shape.Triangles.Num()));
		for (int32 T = 0; T + 2 < Shape.Triangles.Num(); T += 3)
		{
			for (const int32 Corner : { Shape.Triangles[T], Shape.Triangles[T + 2], Shape.Triangles[T + 1] }) { Out.Corners.push_back(static_cast<uint32_t>(Corner)); }
		}
		return Out;
	}

	bool PutTogether(const FOrder& Order, FMade& M, UnitCard::Picture& Out, std::string& Why)
	{
		const FString Models = FPaths::ProjectContentDir() / TEXT("Models");
		if (Order.How == EHow::Vehicle)
		{
			std::string Text, Skin;
			if (!ReadBytes(Models / TEXT("Battle") / (Order.File + TEXT(".json")), Text) || !ReadBytes(Models / TEXT("Battle/Skin") / (Order.File + TEXT(".skin")), Skin))
			{
				Why = "her battle model could not be read";
				return false;
			}
			return UnitCard::Vehicle(Text, Skin, Order.Dress, Order.Seed, Order.bGear, Out, Why);
		}
		UnitCard::Flat Shape = FlatOf(Order.Shape);
		if (Order.How == EHow::Plain)
		{
			// (a point's alpha is how worn its painted metal is, and 255 where it is no painted metal: FMiniatureMesh::Finish)
			std::vector<bool> Metal;
			for (size_t K = 3; K < Shape.Colour.size(); K += 4) { Metal.push_back(Shape.Colour[K] < 255); }
			return UnitCard::Plain(std::move(Shape.At), std::move(Shape.Out), std::move(Shape.Colour), Metal, std::move(Shape.Corners), Out, Why);
		}
		std::string Text, Bytes;
		if (!ReadBytes(Models / (Order.File + TEXT(".json")), Text) || !ReadBytes(Models / TEXT("Hull") / (FPaths::GetCleanFilename(Order.File) + TEXT(".hull")), Bytes))
		{
			Why = "her painted hull could not be read";
			return false;
		}
		AirHullPack::Hull Hull;
		if (!AirHullPack::Read(reinterpret_cast<const uint8_t*>(Bytes.data()), Bytes.size(), Hull, Why))
		{
			return false;
		}
		const AirHullPack::Group* Body = Hull.Find("body");
		if (!Body)
		{
			Why = "her pack has no part named body";
			return false;
		}
		std::vector<AirHullPack::Painted> Marks;
		UnitCard::Surface Blades;
		if (!UnitCard::TakeFlat(Text, Shape, Hull.NearPoints, Marks, Blades, Why))
		{
			return false;
		}
		AirHullPack::Skin Skin;
		Skin.Make(Hull);
		const double Half = AirHullKinds::HalfOf(Body->Low, Body->High);
		M.Runs = AirHullKinds::RunsOf(Half);
		return UnitCard::Aircraft(Hull, Skin, std::move(Marks), std::move(Blades), PointsMost, Half, Out, Why);
	}

	/** The studio's axes, a hundred units a metre: ahead is -X, her right -Y, and the engine's corners run the other way. */
	void PartOf(const UnitCard::Surface& From, const FVector& Middle, FPart& Out)
	{
		const size_t Points = From.Points();
		Out.Of = From.Of;
		Out.Points.Reserve(static_cast<int32>(Points));
		Out.Normals.Reserve(static_cast<int32>(Points));
		Out.Colours.Reserve(static_cast<int32>(Points));
		const bool bAlong = From.Along.size() == Points * 3 && From.Mirrored.size() == Points;
		for (size_t K = 0; K < Points; ++K)
		{
			Out.Points.Add(FVector(From.At[K * 3] * -100.0, From.At[K * 3 + 1] * -100.0, From.At[K * 3 + 2] * 100.0) - Middle);
			Out.Normals.Add(FVector(-From.Out[K * 3], -From.Out[K * 3 + 1], From.Out[K * 3 + 2]));
			Out.Colours.Add(FColor(From.Colour[K * 4], From.Colour[K * 4 + 1], From.Colour[K * 4 + 2], From.Colour[K * 4 + 3]));
			if (bAlong)
			{
				Out.Tangents.Add(FProcMeshTangent(FVector(-From.Along[K * 3], -From.Along[K * 3 + 1], From.Along[K * 3 + 2]), From.Mirrored[K] != 0));
			}
		}
		for (int32 Pair = 0; Pair < 4; ++Pair)
		{
			const std::vector<float>& Uv = From.Uv[Pair];
			for (size_t K = 0; Uv.size() == Points * 2 && K < Points; ++K) { Out.Uv[Pair].Add(FVector2D(Uv[K * 2], Uv[K * 2 + 1])); }
		}
		Out.Triangles.Reserve(static_cast<int32>(From.Corners.size()));
		for (size_t T = 0; T + 2 < From.Corners.size(); T += 3)
		{
			for (const size_t Corner : { T, T + 2, T + 1 }) { Out.Triangles.Add(static_cast<int32>(From.Corners[Corner])); }
		}
	}

	/** Any thread. */
	FMadeRef MakeMachine(const FOrder& Order)
	{
		const double Began = FPlatformTime::Seconds();
		FMadeRef M = MakeShared<FMade, ESPMode::ThreadSafe>();
		M->How = Order.How;
		M->File = Order.File;
		M->Tag = Order.Tag;
		M->Seed = Order.Seed;
		M->Tint = Order.Tint;
		UnitCard::Picture Whole;
		std::string Why;
		if (!PutTogether(Order, *M, Whole, Why) || Whole.Points() == 0)
		{
			M->Said = Why.empty() ? FString(TEXT("nothing came of her files")) : FString(UTF8_TO_TCHAR(Why.c_str()));
			return M;
		}
		M->BattleKind = Whole.Kind;
		const UnitCard::Frame Framed = UnitCard::FrameOf(Whole, Order.How == EHow::Aircraft);
		const FVector Middle(Framed.Middle[0] * -100.0, Framed.Middle[1] * -100.0, Framed.Middle[2] * 100.0);
		M->Radius = Framed.Radius * 100.0;
		M->Extent = FVector(Framed.Half[0], Framed.Half[1], Framed.Half[2]) * 100.0;
		for (size_t K = 0; K + 2 < Framed.Outermost.size(); K += 3)
		{
			M->Framing.Add(FVector(Framed.Outermost[K] * -100.0, Framed.Outermost[K + 1] * -100.0, Framed.Outermost[K + 2] * 100.0));
		}
		TArray<FVector> Points;
		TArray<int32> Triangles;
		for (const UnitCard::Surface& Each : Whole.Of)
		{
			if (Each.Corners.size() >= 3)
			{
				FPart& Part = M->Parts.AddDefaulted_GetRef();
				PartOf(Each, Middle, Part);
				const int32 First = Points.Num();
				Points.Append(Part.Points);
				for (const int32 Corner : Part.Triangles) { Triangles.Add(First + Corner); }
			}
		}
		if (Order.How != EHow::Aircraft)
		{
			M->GroundZ = -Middle.Z; // (a vehicle's file has her standing at nothing)
			M->Under = CardStudio::UnderOf(CardGround::Place::Field, Points, Triangles, M->Radius, M->GroundZ);
		}
		M->bOk = M->Parts.Num() > 0;
		M->Said = FString::Printf(TEXT("%s in %d surfaces, %d points, %d triangles, %.0f ms"), *Order.File, M->Parts.Num(), static_cast<int32>(Whole.Points()), static_cast<int32>(Whole.Triangles()), (FPlatformTime::Seconds() - Began) * 1000.0);
		return M;
	}

	/** As BattleStudio's: a run that only takes pictures makes each machine the moment it is asked for. */
	bool AtOnce()
	{
		return TheaterSpeed::PictureRun() || !TheaterSpeed::PicturesAside();
	}

	void Tell(const FString& Model, const FMade& M, bool bAside)
	{
		if (M.bOk)
		{
			UE_LOG(LogTheater, Display, TEXT("Worn cards: %s: %s (%s)"), *Model, *M.Said, bAside ? TEXT("made aside") : TEXT("made at once"));
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Worn cards: %s: %s (her flat picture stands)"), *Model, *M.Said);
		}
	}

	void Keep(const FString& Model, const FMadeRef& Made)
	{
		FStudio& S = Studio();
		S.Made.Add(Model, Made);
		S.Kept.Remove(Model);
		if (Made.IsValid() && Made->bOk)
		{
			S.Kept.Add(Model);
		}
		while (S.Kept.Num() > KeptMost)
		{
			S.Made.Remove(S.Kept[0]); // (put together again if she is asked for again)
			S.Kept.RemoveAt(0);
		}
	}

	FMadeRef NoneBecause(const FString& Why)
	{
		FMadeRef None = MakeShared<FMade, ESPMode::ThreadSafe>();
		None->Said = Why;
		return None;
	}

	UMaterialInstanceDynamic* InkOn(const TCHAR* Material, UObject* Outer)
	{
		UMaterialInterface* Parent = Load<UMaterialInterface>(FString(Materials) + Material);
		return Parent ? UMaterialInstanceDynamic::Create(Parent, Outer) : nullptr;
	}

	/** The land battle's ink for a vehicle, as FLandArmourInk::InkFor lays it on a dry summer field. */
	UMaterialInterface* ArmourInk(const FMade& M, UObject* Outer)
	{
		UMaterialInstanceDynamic* Ink = InkOn(TEXT("M_LandArmour"), Outer);
		UTexture2D* Sheet = Load<UTexture2D>(ArmourSheet(M.How == EHow::Plain ? FString(PlainSheet) : M.File));
		if (!Ink || !Sheet)
		{
			return nullptr;
		}
		LandArmour::Field On;
		On.Tone = Tone().X;
		const LandArmour::Own Own = LandArmour::OwnOf(M.Seed, M.BattleKind, On);
		const auto Four = [](const float (&V)[4]) { return FLinearColor(V[0], V[1], V[2], V[3]); };
		Ink->SetTextureParameterValue(TEXT("ArmourSheet"), Sheet);
		Ink->SetVectorParameterValue(TEXT("ArmourMine"), Four(Own.Mine));
		Ink->SetVectorParameterValue(TEXT("ArmourAlso"), Four(Own.Also));
		Ink->SetVectorParameterValue(TEXT("ArmourShift"), Four(Own.Shift));
		Ink->SetVectorParameterValue(TEXT("Soil"), FLinearColor(static_cast<float>(On.Soil[0]), static_cast<float>(On.Soil[1]), static_cast<float>(On.Soil[2]), 1.0f));
		Ink->SetScalarParameterValue(TEXT("Rain"), 0.0f);
		Ink->SetScalarParameterValue(TEXT("Snow"), 0.0f);
		return Ink;
	}

	/** An air battle's ink for an aircraft's sheet A or B, or for what is laid over it: AAirBattle::SkinFor, HullFinish and
	 * HullShade in one. Its country has one of the five looks her aircraft fly in, so that no two countries' are the same. */
	UMaterialInterface* HullInk(const FMade& M, bool bSheetB, bool bMarks, UObject* Outer)
	{
		UMaterialInstanceDynamic* Ink = InkOn(bMarks ? TEXT("M_AirHullInk") : TEXT("M_AirHull"), Outer);
		if (!Ink || FMath::Abs(Ink->K2_GetScalarParameterValue(TEXT("HullEdition")) - AirHull::Edition) > 0.001f)
		{
			return nullptr; // (an asset from before this build's nodes: TC_REBUILD=M_AirHull)
		}
		const auto WholeB = [&M]()
		{
			for (const char* What : { "Colour", "Normal", "Finish" })
			{
				if (!Has(AirSheet(M.File, "B", What, FString()))) { return false; }
			}
			return true;
		};
		const char* const Sheet = bSheetB && WholeB() ? "B" : "A";
		for (const char* What : { "Colour", "Normal", "Finish" })
		{
			const FString Hers = AirSheet(M.File, Sheet, What, M.Tag);
			const bool bHers = FCStringAnsi::Strcmp(What, "Colour") == 0 && Has(Hers);
			UTexture2D* Picture = Load<UTexture2D>(bHers ? Hers : AirSheet(M.File, Sheet, What, FString()));
			if (!Picture)
			{
				return nullptr;
			}
			Ink->SetTextureParameterValue(UTF8_TO_TCHAR(What), Picture);
		}
		const AirHullKinds::Finish Look = AirHullKinds::FinishOf(Narrow(M.File));
		const AirHullOwn::Dirt& Each = AirHullKinds::DirtOf(static_cast<int>(M.Seed % static_cast<uint32>(AirGrit::OwnMany)));
		Ink->SetScalarParameterValue(TEXT("Roughness"), 0.9f); // (AAirBattle's PaintRoughness and PaintSpecular)
		Ink->SetScalarParameterValue(TEXT("Specular"), 0.15f);
		Ink->SetScalarParameterValue(TEXT("FillMirror"), 0.0f); // (no sky stands about the studio)
		Ink->SetScalarParameterValue(TEXT("SheenFloor"), bMarks ? FMath::Max(Look.Floor, AirHullKinds::Paint.Floor) : Look.Floor);
		Ink->SetScalarParameterValue(TEXT("SheenSpec"), bMarks ? FMath::Min(Look.Spec, AirHullKinds::Paint.Spec) : Look.Spec);
		if (bMarks)
		{
			Ink->SetScalarParameterValue(TEXT("InkPlain"), 1.0f);
			Ink->SetScalarParameterValue(TEXT("HullTone"), Look.Marks * Each.Marks / AirHullOwn::MarksPainted * Tone().Y);
			Ink->SetScalarParameterValue(TEXT("InkThrough"), Look.Through * Each.Through);
		}
		else
		{
			Ink->SetVectorParameterValue(TEXT("HullTint"), M.Tint);
			Ink->SetScalarParameterValue(TEXT("HullRuns"), static_cast<float>(M.Runs));
			Ink->SetScalarParameterValue(TEXT("HullWorn"), Each.Worn);
			Ink->SetScalarParameterValue(TEXT("HullLean"), Each.Lean);
			Ink->SetScalarParameterValue(TEXT("HullPhase"), Each.Phase);
			Ink->SetScalarParameterValue(TEXT("HullMost"), Each.Worn > 0.0f ? 0.35f : 4.0f);
			Ink->SetScalarParameterValue(TEXT("HullTone"), Look.Tone * Each.Tone * Tone().Y);
		}
		return Ink;
	}

	UMaterialInterface* GlassInk(UObject* Outer)
	{
		UMaterialInstanceDynamic* Ink = InkOn(TEXT("M_AirGlass"), Outer);
		if (!Ink || FMath::Abs(Ink->K2_GetScalarParameterValue(TEXT("GlassEdition")) - static_cast<float>(AirGlass::Edition)) > 0.001f)
		{
			return nullptr;
		}
		const AirGlass::Tune Look = AirGlass::Tune();
		Ink->SetScalarParameterValue(TEXT("GlassVeil"), static_cast<float>(Look.Veil));
		Ink->SetScalarParameterValue(TEXT("GlassFace"), static_cast<float>(Look.Face));
		Ink->SetScalarParameterValue(TEXT("GlassRim"), static_cast<float>(Look.Rim));
		return Ink;
	}

	/** The bit of a paint in WornPaintsProven: one a material. */
	int32 BitOf(UnitCard::Paint Of)
	{
		switch (Of)
		{
		case UnitCard::Paint::Armour: return 1;
		case UnitCard::Paint::SheetA:
		case UnitCard::Paint::SheetB: return 2;
		case UnitCard::Paint::MarksA:
		case UnitCard::Paint::MarksB: return 4;
		case UnitCard::Paint::Glass: return 8;
		case UnitCard::Paint::Plain: break;
		}
		return 0;
	}

	int32 BitsOf(const FMade& M)
	{
		int32 Bits = 0;
		for (const FPart& Part : M.Parts) { Bits |= BitOf(Part.Of); }
		return Bits;
	}

	/** Whether the engine draws its grey stand-in in a sheet's place, the sheet itself being made ready still. */
	bool IsStandIn(UObject* Sheet)
	{
#if WITH_EDITOR
		UTexture* const Picture = Cast<UTexture>(Sheet);
		return Picture && Picture->IsDefaultTexture();
#else
		return false; // (a packaged game's sheets are ready as they are read)
#endif
	}

	UMaterialInterface* InkFor(const FMade& M, UnitCard::Paint Of, UObject* Outer, UMaterialInterface* Flat)
	{
		switch (Of)
		{
		case UnitCard::Paint::Armour: return ArmourInk(M, Outer);
		case UnitCard::Paint::SheetA: return HullInk(M, false, false, Outer);
		case UnitCard::Paint::SheetB: return HullInk(M, true, false, Outer);
		case UnitCard::Paint::MarksA: return HullInk(M, false, true, Outer);
		case UnitCard::Paint::MarksB: return HullInk(M, true, true, Outer);
		case UnitCard::Paint::Glass: return GlassInk(Outer);
		case UnitCard::Paint::Plain: break;
		}
		return Flat;
	}
}

bool ACampaignMapActor::AreWornCardsComing() const
{
	const WornStudio::FStudio& S = WornStudio::Studio();
	return S.bRunning || S.Queue.Num() > 0 || S.Settling.Num() > 0 || CardShipsWaiting.Num() > 0;
}

bool ACampaignMapActor::IsWornPaintReady(const FString& Model) const
{
	using namespace WornStudio;
	const FMadeRef Made = Studio().Made.FindRef(Model);
	const int32 Held = WornCardsHeld.Find(Model);
	if (!Made.IsValid() || Held == INDEX_NONE || (BitsOf(*Made) & ~WornPaintsProven) != 0)
	{
		return false;
	}
	for (int32 K = 0; K < UnitCard::PaintSorts; ++K)
	{
		if (const UMaterialInstance* Ink = Cast<UMaterialInstance>(WornCardInks[Held * UnitCard::PaintSorts + K].Get()))
		{
			for (const FTextureParameterValue& Each : Ink->TextureParameterValues)
			{
				if (IsStandIn(Each.ParameterValue.Get()))
				{
					return false;
				}
			}
		}
	}
	for (const TObjectPtr<UObject>& Each : WornCardShared)
	{
		if (IsStandIn(Each.Get()))
		{
			return false;
		}
	}
	return true;
}

void ACampaignMapActor::SettleWornCards()
{
	using namespace WornStudio;
	FStudio& S = Studio();
	if (S.Settling.Num() == 0 || !PortraitMesh || !PortraitCamera)
	{
		S.Settling.Reset();
		return;
	}
	FSettling& F = S.Settling[0];
	const FString Model = F.Model;
	const double Clock = FPlatformTime::Seconds();
	F.Since = F.Since == 0.0 ? Clock : F.Since;
	const FMadeRef Made = S.Made.FindRef(Model);
	if (!Made.IsValid() || !Made->bOk)
	{
		// (let go of while she waited, with more machines on one screen than are kept: her picture asks for her again)
		S.Settling.RemoveAt(0);
		if (!Made.IsValid())
		{
			PortraitsToRetake.AddUnique(Model);
		}
		return;
	}
	auto Finish = [&]()
	{
		if (F.Trials > 0)
		{
			UE_LOG(LogTheater, Display, TEXT("Worn cards: %s: her paint ready after %.2f s and %d trial pictures"), *Model, Clock - F.Since, F.Trials);
		}
		S.Settling.RemoveAt(0);
		PortraitsToRetake.AddUnique(Model);
	};
	if (!F.bShot || !WornCardsHeld.Contains(Model))
	{
		double Radius = 100.0;
		S.bTrial = true;
		const bool bStaged = StageModel(Model, PortraitMesh, Radius);
		S.bTrial = false;
		if (!bStaged || !WornCardsHeld.Contains(Model))
		{
			S.Settling.RemoveAt(0); // (her ink is not this build's: StageWornMachine has said so, and her flat picture stands)
			return;
		}
		if (IsWornPaintReady(Model))
		{
			Finish(); // (one of a paint that has been tried, and her own sheets are there)
			return;
		}
		if (!WornCardTrial)
		{
			WornCardTrial = NewObject<UTextureRenderTarget2D>(this);
			WornCardTrial->InitCustomFormat(184, 112, PF_B8G8R8A8, false);
			WornCardTrial->UpdateResourceImmediate(true);
		}
		ShootPortrait(Model, false, Radius, WornCardTrial);
		F.bShot = true;
		F.bSaw = false;
		F.Quiet = 0;
		++F.Trials;
		return;
	}
	// (what her ink itself still lacks is asked with every paint counted as proven: here it is the sheets alone that matter)
	const int32 ProvenBefore = WornPaintsProven;
	WornPaintsProven |= BitsOf(*Made);
	const bool bBusy = (GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0) || !IsWornPaintReady(Model);
	WornPaintsProven = ProvenBefore;
	F.bSaw = F.bSaw || bBusy;
	F.Quiet = bBusy ? 0 : F.Quiet + 1;
	if (Clock - F.Since > SettleMost)
	{
		UE_LOG(LogTheater, Warning, TEXT("Worn cards: %s: her paint is not ready after %.0f s (her flat picture stands)"), *Model, SettleMost);
		S.Settling.RemoveAt(0);
		return;
	}
	if (F.Quiet < QuietFrames)
	{
		return;
	}
	if (F.bSaw)
	{
		F.bShot = false; // (once more, now that what was missing has come: it may have kept the rest from being asked for)
		return;
	}
	WornPaintsProven |= BitsOf(*Made);
	Finish();
}

bool ACampaignMapActor::StageWornMachine(const FString& Model, UProceduralMeshComponent* Stage, double& OutRadius)
{
	using namespace WornStudio;
	if (!IsWornCardStyle() || !Stage || !MayWear(Model))
	{
		return false;
	}
	FStudio& S = Studio();
	if (!S.Made.Contains(Model))
	{
		if (S.RunningModel == Model || S.Queue.ContainsByPredicate([&Model](const FOrder& Each) { return Each.Model == Model; }))
		{
			return false; // (her flat picture for now, and this one again as she comes: UpdateWornCards)
		}
		FOrder Order;
		FString Why;
		if (!OrderFor(Model, Order, Why))
		{
			Keep(Model, NoneBecause(Why));
			Tell(Model, *S.Made[Model], false);
			return false;
		}
		if (!AtOnce())
		{
			S.Queue.Add(MoveTemp(Order));
			return false;
		}
		Keep(Model, ShapeFor(Order, Why) ? MakeMachine(Order) : NoneBecause(Why));
		Tell(Model, *S.Made[Model], false);
	}
	const FMadeRef Made = S.Made.FindRef(Model);
	if (!Made.IsValid() || !Made->bOk)
	{
		return false;
	}
	// Her inks: one a paint, held with their sheets for as long as she is one of the last few staged.
	constexpr int32 Sorts = UnitCard::PaintSorts;
	int32 Held = WornCardsHeld.Find(Model);
	if (Held == INDEX_NONE)
	{
		TArray<TObjectPtr<UMaterialInterface>> Inks;
		Inks.SetNum(Sorts);
		for (const FPart& Part : Made->Parts)
		{
			TObjectPtr<UMaterialInterface>& Ink = Inks[static_cast<int32>(Part.Of)];
			Ink = Ink ? Ink.Get() : InkFor(*Made, Part.Of, this, StudioMaterial);
			if (!Ink)
			{
				Keep(Model, NoneBecause(TEXT("her paint is not this build's (run TC_REBUILD=M_LandArmour,M_AirHull,M_AirGlass Tools/build_content.sh)")));
				Tell(Model, *S.Made[Model], false);
				return false;
			}
		}
		for (int32 K = 0; K < Sorts; ++K)
		{
			const UMaterialInstance* const Ink = K == static_cast<int32>(UnitCard::Paint::Plain) ? nullptr : Cast<UMaterialInstance>(Inks[K].Get());
			if (Ink && Ink->Parent)
			{
				WornCardShared.AddUnique(TObjectPtr<UObject>(Ink->Parent.Get()));
			}
		}
		if (Inks[static_cast<int32>(UnitCard::Paint::Armour)])
		{
			for (const TCHAR* const Shared : { TEXT("/Game/Campaign/Textures/Armour/T_ArmourSteel"), TEXT("/Game/Campaign/Textures/Armour/T_ArmourMud") })
			{
				if (UTexture2D* Picture = Has(Shared) ? Load<UTexture2D>(Shared) : nullptr)
				{
					WornCardShared.AddUnique(TObjectPtr<UObject>(Picture));
				}
			}
		}
		while (WornCardsHeld.Num() >= HeldMost)
		{
			WornCardsHeld.RemoveAt(0);
			WornCardInks.RemoveAt(0, Sorts);
		}
		Held = WornCardsHeld.Add(Model);
		WornCardInks.Append(Inks);
	}
	if (!S.bTrial && !AtOnce() && !IsWornPaintReady(Model))
	{
		S.Settle(Model);
		return false; // (her flat picture for now, and this one again as her paint is ready: SettleWornCards)
	}
#if WITH_EDITOR
	if (AtOnce() && !IsWornPaintReady(Model))
	{
		FAssetCompilingManager::Get().FinishAllCompilation(); // (a run that only takes pictures waits here and now)
	}
#endif
	OutRadius = Made->Radius;
	StagedExtent = Made->Extent;
	StagedPoints = Made->Framing;
	Stage->ClearAllMeshSections();
	for (int32 K = 0; K < Made->Parts.Num(); ++K)
	{
		const FPart& Part = Made->Parts[K];
		Stage->CreateMeshSection(K, Part.Points, Part.Triangles, Part.Normals, Part.Uv[0], Part.Uv[1], Part.Uv[2], Part.Uv[3], Part.Colours, Part.Tangents, false);
		Stage->SetMaterial(K, WornCardInks[Held * Sorts + static_cast<int32>(Part.Of)]);
	}
	SetCardGround(Stage, Model, Made->Radius, Made->GroundZ, Made->Under);
	return true;
}

void ACampaignMapActor::UpdateWornCards()
{
	using namespace WornStudio;
	FStudio& S = Studio();
	const int32 Now = !IsWornCardStyle() ? 0 : IsCardGroundStyle() ? 2 : 1;
	if (Now != WornCardsWere)
	{
		if (WornCardsWere >= 0)
		{
			// (turned on OPTIONS: every machine's picture already taken is taken again, one model a frame, into the same picture; the
			// ships' too, which have no worn paint but a sea behind them: CampaignCardGround.cpp)
			TArray<FString> Taken;
			for (const TMap<FString, TObjectPtr<UTextureRenderTarget2D>>* Kept : { &Portraits, &LargePortraits })
			{
				for (const TPair<FString, TObjectPtr<UTextureRenderTarget2D>>& Each : *Kept)
				{
					if (Each.Value) { Taken.AddUnique(Each.Key); }
				}
			}
			Taken.AddUnique(ShowModel);
			int32 Again = 0;
			for (const FString& Model : Taken)
			{
				if (!Model.IsEmpty() && (MayWear(Model) || CardStudio::PlaceFor(Model) != CardGround::Place::None))
				{
					PortraitsToRetake.AddUnique(Model);
					++Again;
				}
			}
			UE_LOG(LogTheater, Display, TEXT("Worn cards: switched %s: %d machines' pictures to take again"), Now ? TEXT("ON") : TEXT("OFF"), Again);
		}
		WornCardsWere = Now;
	}
	if (Now == 0)
	{
		S.Queue.Reset();
		S.Settling.Reset();
	}
	UpdateCardShips(); // (the warships' files: CampaignCardShips.cpp)
	// A machine put together aside comes in.
	if (S.bRunning && (!S.Running.IsValid() || S.Running.IsReady()))
	{
		const FMadeRef Made = S.RunningInto.IsValid() ? *S.RunningInto : FMadeRef();
		const FString Model = MoveTemp(S.RunningModel);
		S.Running = TFuture<void>();
		S.RunningInto.Reset();
		S.RunningModel.Reset();
		S.bRunning = false;
		Keep(Model, Made.IsValid() ? Made : NoneBecause(TEXT("nothing came back")));
		Tell(Model, *S.Made[Model], true);
		if (S.Made[Model]->bOk && Now != 0)
		{
			S.Settle(Model); // (and her pictures again as soon as her paint is known to be ready)
		}
	}
	SettleWornCards();
	// The next one, one at a time: her sheets and her miniature's file first, then she herself on the engine's pool.
	// (Not while several wait for their paint: only so many are kept put together, and the first would be let go of before her turn.)
	if (S.bRunning || S.Queue.Num() == 0 || S.Settling.Num() >= KeptMost / 2)
	{
		return;
	}
	FOrder& Next = S.Queue[0];
	const double Clock = FPlatformTime::Seconds();
	if (Next.Asked == 0.0)
	{
		Next.Asked = Clock;
		TArray<FSoftObjectPath> Paths;
		for (const FString& Package : Next.Assets)
		{
			Paths.Add(FSoftObjectPath(FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package))));
		}
		WornCardSheets = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate());
	}
	const bool bSheets = !WornCardSheets.IsValid() || WornCardSheets->HasLoadCompleted();
	const bool bFile = Next.How == EHow::Vehicle || FMiniatureMesh::WarmFile(Next.File);
	if ((!bSheets || !bFile) && Clock - Next.Asked < WaitMost)
	{
		return;
	}
	FOrder Order = MoveTemp(Next);
	S.Queue.RemoveAt(0);
	FString Why;
	if (!ShapeFor(Order, Why))
	{
		Keep(Order.Model, NoneBecause(Why));
		Tell(Order.Model, *S.Made[Order.Model], true);
		return;
	}
	S.RunningModel = Order.Model;
	S.bRunning = true;
	S.RunningInto = MakeShared<FMadeRef, ESPMode::ThreadSafe>();
	S.Running = Async(EAsyncExecution::ThreadPool, [Order = MoveTemp(Order), Into = S.RunningInto]() { *Into = MakeMachine(Order); });
}
