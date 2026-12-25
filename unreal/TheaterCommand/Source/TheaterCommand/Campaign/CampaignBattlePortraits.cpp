#include "Campaign/CampaignMapActor.h"
#include "Campaign/CampaignMiniatures.h"
#include "Campaign/TheaterSpeed.h"
#include "Battle/LandCrewPicture.h"
#include "Battle/LandKit.h"
#include "Battle/LandMen.h"
#include "Battle/LandScape.h"
#include "TheaterCommand.h"
#include "Async/Async.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/CriticalSection.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/**
 * (Release 2; Brian, 16 December 2026, with his picture of the army tray's grey figures on black: "make the units look
 * more like how they do in the game during a battle".) The studio's pictures of foot soldiers, as the land battle draws
 * its men, behind tc.UI.BattlePortraits.
 *
 * A man of the land battle is a soldier file (Content/Models/Soldiers/soldier_<ARMY>.json, the soldiers thread's: one
 * skeleton, three levels of detail, his clips, faces and helmets) posed and skinned in code by Battle/LandMen's crowd and
 * painted by his army's row of Content/Data/LandBattles/armies.json; ALandBattle::DrawMen copies the skin into a
 * procedural mesh on M_MapSurface (roughness 0.85, specular 0.2: the studio's own StudioMaterial). Here the same crowd
 * does the same for one man: the file is read, the crowd built with no men (a live battle's header), the man added as a
 * rider (Crowd::AddRider: dressed by his army's row, his file's own helmet on), seated on the ground facing the camera
 * (LandMen::WorldOf), posed by one of his clips (idle for a rifleman, walk for a cavalryman, splice_kneel for a pioneer
 * at his work) and skinned at the near level (Crowd::Skin, Crowd::LookOf). Nothing of the battle is copied: the crowd's
 * own calls make him, and the same field-to-Unreal swap as DrawMen turns him to the studio (Unreal's x north, y east).
 *
 * The files are ten to sixteen megabytes of text each, so a man is made aside, on the engine's thread pool, one at a time
 * (his picture meanwhile his patch of ground and his sky), and his pictures are taken again as he comes. A run that only
 * takes pictures (TheaterSpeed::PictureRun) makes him at once; a step run's step waits for him (AreBattlePortraitsComing,
 * FStepPlayer). The last three files read are kept.
 *
 * A gun's crew ("Team:GER:HmgMG34", release 2's Quick building; Brian, 24 December 2026: "are you able to build specific
 * infantry units, machine gun crews, mortar crews and anti-tank cannons?") is made the same way, with the weapon's own
 * battle model set up on the patch and two or four men of the army at it (Battle/LandCrewPicture). It is always the
 * battle's, whatever tc.UI.BattlePortraits says: there is no painted one.
 *
 * Behind him, the studio's backdrop: a photographer's sweep of floor, cove and wall, painted in the battle's own pasture
 * and fair-day haze (LayBackdrop), so the picture is ground and sky, not the studio's black.
 */

namespace
{
	TAutoConsoleVariable<int32> CVarBattlePortraits(
		TEXT("tc.UI.BattlePortraits"), 0,
		TEXT("1 draws the pictures of foot soldiers on the cards (an army's division cards, the turning picture beside them, the bigger card, the TROOPS board) as the land battle draws its men: their army's soldier file, uniform, helmet and rifle, on a patch of meadow under a pale sky; 0 the painted figure on black, as before (as -TheaterBattlePortraits)."));
}

bool ACampaignMapActor::IsBattlePortraitStyle()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("TheaterBattlePortraits"));
	return bAsked || CVarBattlePortraits.GetValueOnGameThread() != 0;
}

namespace BattleStudio
{
	std::string Narrow(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		return std::string(Utf8.Get(), static_cast<size_t>(Utf8.Length()));
	}

	FString Wide(const std::string& Text)
	{
		return FString(UTF8_TO_TCHAR(Text.c_str()));
	}

	/** sRGB as armies.json writes it: six hex digits, no hash (LandMen's Hex reads the last six characters). */
	FString HexOf(const FLinearColor& Colour)
	{
		const FColor S = Colour.ToFColor(true);
		return FString::Printf(TEXT("%02X%02X%02X"), S.R, S.G, S.B);
	}

	bool IsFigure(const FString& Model)
	{
		return Model.StartsWith(TEXT("Soldier:")) || Model.StartsWith(TEXT("Rider:")) || Model.StartsWith(TEXT("Pioneer:")) || Model.StartsWith(TEXT("Alpine:"))
			|| Model.StartsWith(TEXT("Airborne:")) || Model.StartsWith(TEXT("Chosen:"));
	}

	/**
	 * The backdrop's colours (linear). The grass is the battle's own grazed pasture (LandField.cpp's PastureGrazed: July
	 * in the bocage, sRGB 92 114 58); the horizon is the battle's fair-day haze over the bocage (LandScape::AirOf's
	 * HazeInk), taken down to what a lit surface of it shows in the studio's light; the far ground the grass going into
	 * that haze; the sky above it bluer and deeper toward the top. Every one is the art director's to check.
	 */
	struct FInks
	{
		FLinearColor Grass, Lush, Rough, Earth, FarGround, Horizon, Sky, Zenith;
	};

	const FInks& Inks()
	{
		static const FInks Made = []()
		{
			FInks K;
			const LandScape::Air Day = LandScape::AirOf(LandScape::Look::Bocage, 0.0);
			const FLinearColor Haze(static_cast<float>(Day.HazeInk[0]), static_cast<float>(Day.HazeInk[1]), static_cast<float>(Day.HazeInk[2]), 1.0f);
			// (LandField.cpp's pasture tones, as the battle's ground paints them: grazed, lush, rough grazing, bare earth)
			K.Grass = FLinearColor(FColor(92, 114, 58));
			K.Lush = FLinearColor(FColor(76, 102, 50));
			K.Rough = FLinearColor(FColor(118, 120, 72));
			K.Earth = FLinearColor(FColor(112, 92, 68));
			K.Horizon = FLinearColor(Haze.R * 0.78f, Haze.G * 0.78f, Haze.B * 0.78f, 1.0f);
			K.FarGround = FMath::Lerp(K.Grass, K.Horizon, 0.45f);
			K.Sky = FLinearColor(Haze.R * 0.50f, Haze.G * 0.58f, Haze.B * 0.74f, 1.0f);
			K.Zenith = FLinearColor(Haze.R * 0.38f, Haze.G * 0.46f, Haze.B * 0.64f, 1.0f);
			return K;
		}();
		return Made;
	}

	FColor Byte(FLinearColor C)
	{
		C.A = 1.0f;
		return C.ToFColor(true);
	}

	/**
	 * His patch of ground, on the stage with him (it turns with the showpiece): the battle's pasture tones mottled point by
	 * point, the footprint's shade under him (the battle's M_LandShade, here in the paint, since nothing in the studio
	 * casts a shadow), and at its rim the plain grass the backdrop's floor begins with. Feet at 0, Unreal's centimetres.
	 */
	void LayPatch(FMiniatureMesh& Built)
	{
		const FInks& K = Inks();
		static const double Rings[] = { 12.0, 24.0, 36.0, 50.0, 66.0, 84.0, 104.0, 125.0 };
		const int32 RingCount = UE_ARRAY_COUNT(Rings);
		const int32 Sides = 40;
		const double Lift = 0.3; // (a few millimetres over his soles, so the ground does not flicker with them)
		auto Ink = [&K](double Radius, uint64_t Seed)
		{
			const double U = LandScape::Unit(LandScape::Hash(Seed, 0x9A7C4ull));
			const FLinearColor Mottle = U < 0.45 ? K.Grass : U < 0.75 ? K.Lush : U < 0.93 ? K.Rough : K.Earth;
			FLinearColor C = FMath::Lerp(K.Grass, Mottle, 0.7f);
			const float Shade = static_cast<float>(0.6 + 0.4 * LandScape::Smooth(16.0, 58.0, Radius));
			C = FLinearColor(C.R * Shade, C.G * Shade, C.B * Shade, 1.0f);
			return Byte(FMath::Lerp(C, K.Grass, static_cast<float>(LandScape::Smooth(95.0, 125.0, Radius))));
		};
		const int32 Middle = Built.Add(FVector(0.0, 0.0, Lift), FVector::UpVector, Ink(0.0, 1));
		const int32 First = Built.Vertices.Num();
		for (int32 R = 0; R < RingCount; ++R)
		{
			for (int32 S = 0; S < Sides; ++S)
			{
				const double Angle = UE_DOUBLE_TWO_PI * (S + 0.5 * (R % 2)) / Sides;
				Built.Add(FVector(FMath::Cos(Angle) * Rings[R], FMath::Sin(Angle) * Rings[R], Lift), FVector::UpVector,
					Ink(Rings[R], static_cast<uint64_t>(R + 1) * 1000ull + static_cast<uint64_t>(S)));
			}
		}
		auto At = [First](int32 R, int32 S) { return First + R * Sides + (S % Sides); };
		for (int32 S = 0; S < Sides; ++S)
		{
			Built.Face(Middle, At(0, S), At(0, S + 1), FVector::UpVector);
		}
		for (int32 R = 0; R + 1 < RingCount; ++R)
		{
			for (int32 S = 0; S < Sides; ++S)
			{
				Built.Face(At(R, S), At(R, S + 1), At(R + 1, S), FVector::UpVector);
				Built.Face(At(R, S + 1), At(R + 1, S + 1), At(R + 1, S), FVector::UpVector);
			}
		}
	}

	/**
	 * The backdrop, a still mesh of its own about his feet: a studio's sweep, as a photographer hangs his paper. Its floor
	 * runs from well in front of him (under the large picture's foot) back to a cove 1.7 m behind him, which curves up
	 * 0.6 m into a wall 2.3 m behind him; floor, cove and wall square to the cameras' way in (AimStudioCamera's look from
	 * in front, to one side and above, turned level) and 14 m wide. Its colours go by height: the floor the battle's grass
	 * going into the far ground, the cove the far ground going into the haze, the wall the haze to the sky by 0.7 m and
	 * the sky deepening above. The cameras look down at a man (21 degrees), so no true horizon is ever in their pictures:
	 * from them this sweep puts a horizon behind his belt and the sky over his shoulders, in the small pictures, the
	 * turning one and the large. Every point faces straight up, so the whole of it takes the studio's day evenly, as open
	 * ground does. (The cameras stand some 5 to 10 m off, outside it: it is open toward them.)
	 */
	void LayBackdrop(FMiniatureMesh& M)
	{
		const FInks& K = Inks();
		const double Floor = -2.0;               // (under his patch, which lies over it)
		const double Near = -450.0;              // (toward the cameras)
		const double Wall = 230.0, Bend = 60.0, Top = 700.0, HalfWide = 700.0;
		const double HazeUp = 25.0, SkyUp = 70.0, DeepUp = 320.0;
		// (the cameras' way in, level: AimStudioCamera's From turned round; and across it)
		const FVector In = FVector(0.78, 0.5, 0.0).GetSafeNormal();
		const FVector Across(-In.Y, In.X, 0.0);
		TArray<FVector2D> Profile; // (in, up)
		for (const double X : { Near, -200.0, 0.0, 120.0, Wall - Bend })
		{
			Profile.Add(FVector2D(X, Floor));
		}
		for (int32 Step = 1; Step <= 6; ++Step)
		{
			const double A = UE_DOUBLE_HALF_PI * Step / 6.0;
			Profile.Add(FVector2D(Wall - Bend + Bend * FMath::Sin(A), Floor + Bend * (1.0 - FMath::Cos(A))));
		}
		for (const double Z : { 80.0, 100.0, 130.0, 170.0, 230.0, 320.0, 450.0, Top })
		{
			Profile.Add(FVector2D(Wall, Z));
		}
		auto Ink = [&](const FVector2D& At)
		{
			const double Up = At.Y - Floor;
			if (Up <= 0.5)
			{
				return Byte(FMath::Lerp(K.Grass, K.FarGround, static_cast<float>(LandScape::Smooth(120.0, Wall - Bend, At.X))));
			}
			if (Up <= HazeUp) { return Byte(FMath::Lerp(K.FarGround, K.Horizon, static_cast<float>(LandScape::Smooth(0.0, HazeUp, Up)))); }
			if (Up <= SkyUp) { return Byte(FMath::Lerp(K.Horizon, K.Sky, static_cast<float>(LandScape::Smooth(HazeUp, SkyUp, Up)))); }
			return Byte(FMath::Lerp(K.Sky, K.Zenith, static_cast<float>(LandScape::Smooth(SkyUp, DeepUp, Up))));
		};
		const int32 Columns = 8;
		const int32 First = M.Vertices.Num();
		for (const FVector2D& At : Profile)
		{
			const FColor Colour = Ink(At);
			for (int32 C = 0; C <= Columns; ++C)
			{
				const double Side = -HalfWide + 2.0 * HalfWide * C / Columns;
				M.Add(In * At.X + Across * Side + FVector(0.0, 0.0, At.Y), FVector::UpVector, Colour);
			}
		}
		auto Corner = [First](int32 P, int32 C) { return First + P * (Columns + 1) + C; };
		for (int32 P = 0; P + 1 < Profile.Num(); ++P)
		{
			// (the side seen: up off the floor, toward the cameras off the wall)
			const FVector2D Way = (Profile[P + 1] - Profile[P]).GetSafeNormal();
			const FVector Seen = In * -Way.Y + FVector(0.0, 0.0, Way.X);
			for (int32 C = 0; C < Columns; ++C)
			{
				M.Face(Corner(P, C), Corner(P, C + 1), Corner(P + 1, C), Seen);
				M.Face(Corner(P, C + 1), Corner(P + 1, C + 1), Corner(P + 1, C), Seen);
			}
		}
	}

	/** A figure made for the studio: the battle's own man, in Unreal's terms. */
	struct FFigure
	{
		bool bOk = false;
		TArray<FVector> Points;   // centimetres, his feet at 0, his front toward -X and his right toward -Y (the studio's)
		TArray<FVector> Normals;
		TArray<FColor> Colours;   // sRGB as LandMen paints him; alpha as DrawMen writes it (Look::Alpha: 255 but under tc.Look.Worn)
		TArray<int32> Triangles;
		FString Said;             // one line for the log: what was read and drawn, or why not
	};
	using FFigureRef = TSharedPtr<FFigure, ESPMode::ThreadSafe>;

	/** All a man needs to be made off the game thread: settled on it (files, rows, his pose), plain values only. */
	struct FOrder
	{
		FString Model;            // "Soldier:SWE"
		FString Path, Fallback;   // his soldier file; the usual one where Path is the detailed one
		FString How;              // why that file, for the log
		std::string FileArmy;     // its name to the crowd ("POL")
		std::string Row;          // the armies.json row he is painted by
		std::string Armies;       // armies.json's text
		std::string OwnRow;       // a row in armies.json's shape of the nation's own campaign kit, where armies.json has none
		std::string Clip;
		float At = 0.0f;
		uint64_t Seed = 1;
		// (a gun's crew: her battle model's file, the coat she wears, and how far she is turned for her picture, degrees)
		FString Weapon;
		LandKit::Dress Dress;
		float Turn = 0.0f;
	};

	/** The soldier files read, the last three kept (a file is some megabytes held): read on any thread, one at a time. */
	struct FShelf
	{
		FCriticalSection Gate;
		std::vector<std::pair<std::string, std::shared_ptr<const LandMen::Soldier>>> Kept; // the last used at the back
	};

	FShelf& Shelf()
	{
		static FShelf* One = new FShelf(); // (never freed: a file may still be being read as the game closes)
		return *One;
	}

	std::shared_ptr<const LandMen::Soldier> SoldierAt(const FString& Path, FString& OutWhy)
	{
		const std::string Key = Narrow(Path);
		FShelf& S = Shelf();
		{
			FScopeLock Hold(&S.Gate);
			for (size_t K = 0; K < S.Kept.size(); ++K)
			{
				if (S.Kept[K].first == Key)
				{
					std::pair<std::string, std::shared_ptr<const LandMen::Soldier>> Found = S.Kept[K];
					S.Kept.erase(S.Kept.begin() + static_cast<std::ptrdiff_t>(K));
					S.Kept.push_back(Found);
					return Found.second;
				}
			}
		}
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			OutWhy = FString::Printf(TEXT("%s could not be read"), *FPaths::GetCleanFilename(Path));
			return nullptr;
		}
		size_t Skip = 0;
		if (Bytes.Num() >= 3 && Bytes[0] == 0xEF && Bytes[1] == 0xBB && Bytes[2] == 0xBF)
		{
			Skip = 3; // (a byte-order mark, which the files' own reader would not take)
		}
		const std::string Text(reinterpret_cast<const char*>(Bytes.GetData()) + Skip, static_cast<size_t>(Bytes.Num()) - Skip);
		Bytes.Empty();
		std::shared_ptr<LandMen::Soldier> Read = std::make_shared<LandMen::Soldier>();
		std::string Error;
		if (!Read->Load(Text, Error, false))
		{
			OutWhy = FString::Printf(TEXT("%s: %s"), *FPaths::GetCleanFilename(Path), *Wide(Error));
			return nullptr;
		}
		FScopeLock Hold(&S.Gate);
		S.Kept.emplace_back(Key, Read);
		while (S.Kept.size() > 3)
		{
			S.Kept.erase(S.Kept.begin());
		}
		return Read;
	}

	/** The gun and her crew into Out, in Unreal's terms; false, and why. (Any thread; Crowd built, the men's file in it.) */
	bool MakeCrew(const FOrder& O, LandMen::Crowd& Crowd, const LandMen::Soldier& Men, FFigure& Out, FString& OutWhy)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *O.Weapon))
		{
			OutWhy = FString::Printf(TEXT("%s could not be read"), *FPaths::GetCleanFilename(O.Weapon));
			return false;
		}
		LandCrewPicture::Picture Made;
		std::string Error;
		if (!LandCrewPicture::Make(Crowd, Men, O.FileArmy, O.Row, O.Seed, Narrow(Text), O.Dress, Made, Error))
		{
			OutWhy = FString::Printf(TEXT("%s: %s"), *FPaths::GetCleanFilename(O.Weapon), *Wide(Error));
			return false;
		}
		Made.Settle(O.Turn, 1.2f); // (onto LayPatch's ground, 1.25 m about the middle, and clear of the backdrop's cove)
		// (the weapon's own axes, x the way she fires, y her right, z up, metres: a front toward -X and a right toward -Y)
		const int32 Points = static_cast<int32>(Made.Points.size() / 3);
		Out.Points.SetNumUninitialized(Points);
		Out.Normals.SetNumUninitialized(Points);
		Out.Colours.SetNumUninitialized(Points);
		for (int32 P = 0; P < Points; ++P)
		{
			const size_t K = static_cast<size_t>(P) * 3, C = static_cast<size_t>(P) * 4;
			Out.Points[P] = FVector(Made.Points[K] * -100.0, Made.Points[K + 1] * -100.0, Made.Points[K + 2] * 100.0);
			Out.Normals[P] = FVector(-Made.Facings[K], -Made.Facings[K + 1], Made.Facings[K + 2]);
			Out.Colours[P] = FColor(Made.Colours[C], Made.Colours[C + 1], Made.Colours[C + 2], Made.Colours[C + 3]);
		}
		Out.Triangles.Reserve(static_cast<int32>(Made.Triangles.size()));
		for (const uint32_t Corner : Made.Triangles)
		{
			Out.Triangles.Add(static_cast<int32>(Corner));
		}
		Out.Said = FString::Printf(TEXT("%s, %d men"), *Wide(Made.Title), Made.Men);
		return Points > 0;
	}

	/** The man made, as the battle makes him (any thread: his own crowd, the shelf's file read only). */
	FFigureRef MakeFigure(const FOrder& O)
	{
		const double Began = FPlatformTime::Seconds();
		FFigureRef Out = MakeShared<FFigure, ESPMode::ThreadSafe>();
		FString Why, Path = O.Path;
		std::shared_ptr<const LandMen::Soldier> File = SoldierAt(Path, Why);
		if (!File && !O.Fallback.IsEmpty())
		{
			Path = O.Fallback; // (as the battle does: a detailed file that does not load gives way to the usual one)
			File = SoldierAt(Path, Why);
		}
		if (!File)
		{
			Out->Said = Why;
			return Out;
		}
		LandMen::Crowd Crowd;
		std::string Error;
		if (!O.Armies.empty() && !Crowd.ReadArmies(O.Armies, Error))
		{
			Out->Said = FString::Printf(TEXT("armies.json: %s"), *Wide(Error));
			return Out;
		}
		if (!O.OwnRow.empty() && !Crowd.ReadArmies(O.OwnRow, Error))
		{
			Out->Said = FString::Printf(TEXT("its own kit's row: %s"), *Wide(Error));
			return Out;
		}
		Crowd.AddSoldier(O.FileArmy, File);
		// (a crowd with no men, as a live battle's header is: the riders are added after it)
		LandMen::Crowd::Options With;
		With.Front = "west";
		With.bReadRounds = false;
		const LandMen::GroundFn Flat = [](double, double) { return LandMen::Ground(); };
		if (!Crowd.Build("{\"seed\": 1, \"date\": \"June 1943\", \"blocks\": [], \"men\": []}", Flat, With, Error))
		{
			Out->Said = FString::Printf(TEXT("the crowd: %s"), *Wide(Error));
			return Out;
		}
		if (!O.Weapon.IsEmpty())
		{
			Out->bOk = MakeCrew(O, Crowd, *File, *Out, Why);
			Out->Said = Out->bOk ? FString::Printf(TEXT("%s of %s (%s), painted by %s: %d points, %d triangles, made in %.0f ms"), *Out->Said, *FPaths::GetCleanFilename(Path), *O.How, *Wide(O.Row),
				Out->Points.Num(), Out->Triangles.Num() / 3, (FPlatformTime::Seconds() - Began) * 1000.0) : Why;
			return Out;
		}
		const int Man = Crowd.AddRider(O.FileArmy, O.Row, O.Seed, O.Row);
		if (Man < 0)
		{
			Out->Said = TEXT("the crowd would not take him");
			return Out;
		}
		int Clip = File->ClipIndex(O.Clip);
		if (Clip < 0)
		{
			Clip = File->ClipIndex("idle");
		}
		if (Clip < 0 && !File->Clips.empty())
		{
			Clip = 0;
		}
		// (on his feet on flat ground, facing south: in Unreal's terms his front toward -X, as every model in the studio)
		LandMen::Placing Stand;
		Stand.Facing = 3.14159265358979f;
		LandMen::Crowd::Ride Ride;
		Ride.bShown = true;
		Ride.Seat = LandMen::WorldOf(Stand, Flat);
		Ride.Clip = Clip;
		Ride.Time = O.At;
		Crowd.SetRide(Man, Ride);
		Crowd.SetEye(0.0, -4.0, 1.6);
		Crowd.Update(0.0);
		const int Points = Crowd.PointsOf(Man, LandMen::Near);
		std::vector<float> At(static_cast<size_t>(std::max(Points, 0)) * 3), Facing(At.size());
		const int Skinned = Points > 0 ? Crowd.Skin(Man, LandMen::Near, At.data(), Facing.data()) : 0;
		const LandMen::Look& Paint = Crowd.LookOf(Man, LandMen::Near);
		if (Points <= 0 || Skinned != Points || Paint.Points != Points || Paint.Rgb.size() < static_cast<size_t>(Points) * 3)
		{
			Out->Said = FString::Printf(TEXT("%s: his near mesh did not come whole (%d points, %d skinned, %d painted)"), *FPaths::GetCleanFilename(Path), Points, Skinned, Paint.Points);
			return Out;
		}
		// (the field's x east, y north, z up, metres, to Unreal's x north, y east, centimetres: ALandBattle::DrawMen's swap)
		Out->Points.SetNumUninitialized(Points);
		Out->Normals.SetNumUninitialized(Points);
		Out->Colours.SetNumUninitialized(Points);
		for (int32 P = 0; P < Points; ++P)
		{
			const size_t K = static_cast<size_t>(P) * 3;
			Out->Points[P] = FVector(At[K + 1] * 100.0, At[K] * 100.0, At[K + 2] * 100.0);
			Out->Normals[P] = FVector(Facing[K + 1], Facing[K], Facing[K + 2]);
			Out->Colours[P] = FColor(Paint.Rgb[K], Paint.Rgb[K + 1], Paint.Rgb[K + 2], Paint.Alpha(static_cast<size_t>(P)));
		}
		Out->Triangles.Reserve(static_cast<int32>(Paint.Triangles.size()));
		for (const uint32_t Corner : Paint.Triangles)
		{
			if (Corner >= static_cast<uint32_t>(Points))
			{
				Out->Said = FString::Printf(TEXT("%s: a triangle past his points"), *FPaths::GetCleanFilename(Path));
				Out->Points.Reset();
				return Out;
			}
			Out->Triangles.Add(static_cast<int32>(Corner));
		}
		const FString ClipName = Clip >= 0 ? Wide(File->Clips[static_cast<size_t>(Clip)].Name) : FString(TEXT("his rest pose"));
		Out->Said = FString::Printf(TEXT("%s (%s), painted by %s, %s at %.2f s: %d points, %d triangles, made in %.0f ms"), *FPaths::GetCleanFilename(Path), *O.How,
			*Wide(O.Row), *ClipName, O.At, Points, Out->Triangles.Num() / 3, (FPlatformTime::Seconds() - Began) * 1000.0);
		Out->bOk = true;
		return Out;
	}

	/** The game thread's side: the men made, the orders waiting, the one being made. */
	struct FStudio
	{
		TMap<FString, FFigureRef> Made;
		TArray<FOrder> Queue;
		TFuture<void> Running;   // (as the battles' own work aside: a TFuture<void>, its man left in RunningInto)
		TSharedPtr<FFigureRef, ESPMode::ThreadSafe> RunningInto;
		FString RunningModel;
		bool bRunning = false;
		bool bArmiesRead = false;
		std::string ArmiesText;
		TSet<FString> Rows;
		TMap<FString, FString> StandIns;
		TArray<FString> DefaultPaints; // ("_default"'s row, by the paints' numbers)
	};

	FStudio& Studio()
	{
		static FStudio* One = new FStudio(); // (never freed, as the shelf)
		return *One;
	}

	void ReadArmiesOnce(FStudio& S)
	{
		if (S.bArmiesRead)
		{
			return;
		}
		S.bArmiesRead = true;
		FString Text;
		const FString Path = FPaths::ProjectContentDir() / TEXT("Data/LandBattles/armies.json");
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle portraits: no %s: every army in its campaign kit"), *Path);
			return;
		}
		S.ArmiesText = Narrow(Text);
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		const TSharedPtr<FJsonObject>* Armies = nullptr;
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !Root->TryGetObjectField(TEXT("armies"), Armies) || !Armies || !Armies->IsValid())
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle portraits: armies.json has no armies"));
			return;
		}
		const std::vector<std::string>& Names = LandMen::PaintNames();
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Row : (*Armies)->Values)
		{
			if (!Row.Value.IsValid() || Row.Value->Type != EJson::Object)
			{
				continue;
			}
			S.Rows.Add(Row.Key);
			const TSharedPtr<FJsonObject> One = Row.Value->AsObject();
			FString Stand;
			if (One.IsValid() && One->TryGetStringField(TEXT("standIn"), Stand) && !Stand.IsEmpty())
			{
				S.StandIns.Add(Row.Key, Stand);
			}
			const TSharedPtr<FJsonObject>* Paints = nullptr;
			if (Row.Key == TEXT("_default") && One.IsValid() && One->TryGetObjectField(TEXT("paints"), Paints) && Paints && Paints->IsValid())
			{
				for (const std::string& Name : Names)
				{
					const TSharedPtr<FJsonValue> Entry = (*Paints)->TryGetField(Wide(Name));
					FString Hex;
					if (Entry.IsValid() && Entry->Type == EJson::String)
					{
						Hex = Entry->AsString();
					}
					else if (Entry.IsValid() && Entry->Type == EJson::Object && Entry->AsObject().IsValid())
					{
						Entry->AsObject()->TryGetStringField(TEXT("rgb"), Hex);
					}
					S.DefaultPaints.Add(Hex);
				}
			}
		}
	}

	/** armies.json's row for a nation it has none for: the seven paints of its rifleman's campaign kit (the art director's
	 * table), the rest "_default"'s (skin, wood, steel, leather and so on); the file's own helmet. */
	std::string OwnRowFor(const FStudio& S, const FString& Row, const FString& Tag)
	{
		TArray<FLinearColor> Kit;
		FMiniatureMesh::FigureKit(Tag, &Kit);
		// (where "_default" says nothing: the sculpted figure's own, CampaignSoldiers.cpp's Figure, and armies.json's American row)
		static const TCHAR* const Plain[] = { TEXT("8B7B52"), TEXT("7A6E4A"), TEXT("2A2420"), TEXT("6A6046"), TEXT("5A4630"), TEXT("50513A"), TEXT("8A8261"),
			TEXT("C49A78"), TEXT("5E4128"), TEXT("3B3D3A"), TEXT("6E6446"), TEXT("4A4434"), TEXT("2B2622"), TEXT("8C8460"), TEXT("3A3028") };
		const std::vector<std::string>& Names = LandMen::PaintNames();
		FString Json = FString::Printf(TEXT("{\"armies\": {\"%s\": {\"helmets\": \"own\", \"paints\": {"), *Row);
		for (int32 P = 0; P < static_cast<int32>(Names.size()); ++P)
		{
			FString Hex;
			if (Kit.IsValidIndex(P))
			{
				Hex = HexOf(Kit[P]);
			}
			else if (P == 10 && Kit.Num() > 0)
			{
				Hex = HexOf(Kit[0] * 0.92f); // (the coat: the tunic's cloth, as a cold-weather file would wear it)
			}
			else if (P == 11 && Kit.Num() > 0)
			{
				Hex = HexOf(Kit[0] * 0.75f);
			}
			else if (S.DefaultPaints.IsValidIndex(P) && S.DefaultPaints[P].Len() >= 6)
			{
				Hex = S.DefaultPaints[P].Right(6);
			}
			else
			{
				Hex = P < static_cast<int32>(UE_ARRAY_COUNT(Plain)) ? FString(Plain[P]) : FString(TEXT("808080"));
			}
			Json += FString::Printf(TEXT("%s\"%s\": \"%s\""), P > 0 ? TEXT(", ") : TEXT(""), *Wide(Names[static_cast<size_t>(P)]), *Hex);
		}
		Json += TEXT("}}}}");
		return Narrow(Json);
	}

	/** The battle's army for a campaign tag where the two differ. */
	FString ArmyOf(const FString& Tag)
	{
		if (Tag == TEXT("JPN")) { return TEXT("JAP"); }
		if (Tag == TEXT("US")) { return TEXT("USA"); }
		if (Tag == TEXT("ENG") || Tag == TEXT("GBR")) { return TEXT("UK"); }
		if (Tag == TEXT("USSR") || Tag == TEXT("SU") || Tag == TEXT("RUS")) { return TEXT("SOV"); }
		return Tag;
	}

	/** The soldier file whose own helmet is that head, for a nation with no file and no stand-in of its own (rulings 78 and
	 * 79: a head shared by the record). A head of our own (dome, peaked, sun, field cap) and the round helmet take the
	 * battle's own stand-in for an army with no file, the Pole (LandMen's MakeMan). */
	FString BodyForHead(const FString& Head)
	{
		if (Head == TEXT("stahl")) { return TEXT("GER"); }
		if (Head == TEXT("brodie")) { return TEXT("UK"); }
		if (Head == TEXT("soviet")) { return TEXT("SOV"); }
		if (Head == TEXT("adrian")) { return TEXT("FRA"); }
		if (Head == TEXT("pot")) { return TEXT("USA"); }
		if (Head == TEXT("cap") || Head == TEXT("eastern")) { return TEXT("JAP"); }
		return TEXT("POL");
	}

	/** Which of his clips shows each kind, and how far in (seconds): the art director's to choose. */
	void PoseOf(const FString& Kind, std::string& OutClip, float& OutAt)
	{
		if (Kind == TEXT("Rider"))
		{
			OutClip = "walk"; // (the battle has no horses: a cavalryman as its horse holders go, walking, his rifle in hand)
			OutAt = 0.3f;
		}
		else if (Kind == TEXT("Pioneer"))
		{
			OutClip = "splice_kneel"; // (kneeling at his work, his rifle slung: the field clips' signaller and sapper)
			OutAt = 1.0f;
		}
		else if (Kind == TEXT("Alpine"))
		{
			OutClip = "fire_kneel"; // (a mountain rifleman: down on one knee, his rifle at his shoulder)
			OutAt = 0.0f;
		}
		else if (Kind == TEXT("Airborne"))
		{
			OutClip = "run"; // (a paratrooper: on the ground and off at a run)
			OutAt = 0.2f;
		}
		else if (Kind == TEXT("Chosen"))
		{
			OutClip = "advance"; // (one of the country's own formations, the Guards or the Marines: its machine gunner going forward)
			OutAt = 0.3f;
		}
		else
		{
			OutClip = "idle"; // (standing at ease with his rifle)
			OutAt = 1.2f;
		}
	}

	/** How far a crew's gun is turned clockwise from the way every model faces, so that her men are seen beside her and not
	 * behind her (degrees; chosen by eye from Tools/crew_pictures' paintings). */
	float TurnOf(const FString& Weapon)
	{
		return Weapon.StartsWith(TEXT("Mortar")) ? 45.0f : Weapon.StartsWith(TEXT("Hmg")) ? 52.0f : 22.0f;
	}

	bool OrderFor(FStudio& S, const FString& Model, const FString& Kind, const FString& Whose, FOrder& Out, FString& OutWhy)
	{
		ReadArmiesOnce(S);
		// (a crew's: the nation and the weapon's file, "GER:HmgMG34")
		FString Tag = Whose, Weapon;
		if (Kind == TEXT("Team") && !Whose.Split(TEXT(":"), &Tag, &Weapon))
		{
			OutWhy = TEXT("no weapon named");
			return false;
		}
		const FString Folder = FPaths::ProjectContentDir() / TEXT("Models/Soldiers");
		auto FileOf = [&Folder](const FString& Army) { return Folder / (TEXT("soldier_") + Army + TEXT(".json")); };
		auto Has = [&FileOf](const FString& Army) { return !Army.IsEmpty() && FPaths::FileExists(FileOf(Army)); };
		const FString Army = ArmyOf(Tag);
		const FString* Stand = S.StandIns.Find(Army);
		FString File, How;
		if (Has(Army))
		{
			File = Army;
			How = TEXT("its own");
		}
		else if (Stand && Has(*Stand))
		{
			File = *Stand;
			How = TEXT("armies.json's stand-in");
		}
		else
		{
			const FString Head = FMiniatureMesh::FigureKit(Tag);
			File = BodyForHead(Head);
			How = FString::Printf(TEXT("by its head, %s"), *Head);
			if (!Has(File))
			{
				File = TEXT("POL");
				How += TEXT(", the Pole's");
			}
		}
		if (!Has(File))
		{
			OutWhy = FString::Printf(TEXT("no soldier file in %s"), *Folder);
			return false;
		}
		Out.Model = Model;
		Out.Path = FileOf(File);
		Out.How = How;
		if (Kind == TEXT("Chosen"))
		{
			// (the same army's man with its light machine gun, America's with the automatic rifle: files the land battle has. Until
			// 1942 the Germans' is the MG 34. Without one, its rifleman in this pose)
			for (const TCHAR* With : { FMiniatureMesh::Year < 1942 ? TEXT("_lmg34") : TEXT("_lmg"), TEXT("_lmg"), TEXT("_bar") })
			{
				if (Has(File + With))
				{
					Out.Path = FileOf(File + With);
					Out.How += TEXT(", its machine gunner");
					break;
				}
			}
		}
		// (soldiers at the vehicles' detail, as the battle reads them under -TheaterLandDetailMen: the detailed man where
		// the soldiers thread has made him, the usual one if he will not load)
		const FString Detail = Folder / TEXT("Detail") / (TEXT("soldier_") + File + TEXT(".json"));
		if (Weapon.IsEmpty() && Kind != TEXT("Chosen") && FParse::Param(FCommandLine::Get(), TEXT("TheaterLandDetailMen")) && FPaths::FileExists(Detail))
		{
			Out.Fallback = Out.Path;
			Out.Path = Detail;
			Out.How += TEXT(", in detail");
		}
		Out.FileArmy = Narrow(File);
		Out.Armies = S.ArmiesText;
		if (S.Rows.Contains(Army))
		{
			Out.Row = Narrow(Army);
		}
		else
		{
			const FString Own = TEXT("TC_") + Tag;
			Out.Row = Narrow(Own);
			Out.OwnRow = OwnRowFor(S, Own, Tag);
		}
		PoseOf(Kind, Out.Clip, Out.At);
		Out.Seed = static_cast<uint64_t>(GetTypeHash(Tag)) * 2654435761ull + 17ull;
		if (Kind == TEXT("Alpine")) { Out.Seed += 101ull; }        // (another man than the infantry's)
		else if (Kind == TEXT("Airborne")) { Out.Seed += 202ull; }
		else if (Kind == TEXT("Chosen")) { Out.Seed += 303ull; }
		if (!Weapon.IsEmpty())
		{
			Out.Weapon = FPaths::ProjectContentDir() / TEXT("Models/Battle") / (Weapon + TEXT(".json"));
			Out.Turn = TurnOf(Weapon);
			Out.Seed += static_cast<uint64_t>(GetTypeHash(Weapon)) * 40503ull; // (each gun has a crew of its own)
			Out.Dress.Nation = Narrow(Army);
			Out.Dress.Year = FMiniatureMesh::Year;
			Out.Dress.Month = 7;
		}
		return true;
	}

	/** A run that only takes pictures (TheaterSpeed::PictureRun: the photographer arranges each picture the moment it
	 * asks), or one that takes every picture in its press's frame (tc.Speed.PicturesAside 0), makes each man at once. A
	 * step run makes him aside, as a player meets him, and its step player waits for him (AreBattlePortraitsComing). */
	bool AtOnce()
	{
		return TheaterSpeed::PictureRun() || !TheaterSpeed::PicturesAside();
	}

	void Tell(const FString& Model, const FFigure& F, bool bAside)
	{
		if (F.bOk)
		{
			UE_LOG(LogTheater, Display, TEXT("Battle portraits: %s: %s (%s)"), *Model, *F.Said, bAside ? TEXT("made aside") : TEXT("made at once"));
		}
		else
		{
			UE_LOG(LogTheater, Warning, TEXT("Battle portraits: %s: %s (the painted figure stands instead)"), *Model, *F.Said);
		}
	}
}

bool ACampaignMapActor::AreBattlePortraitsComing() const
{
	const BattleStudio::FStudio& S = BattleStudio::Studio();
	return S.bRunning || S.Queue.Num() > 0 || PortraitsToRetake.Num() > 0 || AreWornCardsComing();
}

FLinearColor ACampaignMapActor::BattleBackdropColour()
{
	FLinearColor Horizon = BattleStudio::Inks().Horizon;
	Horizon.A = 1.0f;
	return Horizon;
}

bool ACampaignMapActor::StageBattleFigure(const FString& Model, const FString& Kind, const FString& Tag, FMiniatureMesh& Built, TArray<FVector>& OutFraming)
{
	BattleStudio::FStudio& S = BattleStudio::Studio();
	if (const BattleStudio::FFigureRef* Made = S.Made.Find(Model))
	{
		if (!Made->IsValid() || !(*Made)->bOk)
		{
			return false;
		}
		const BattleStudio::FFigure& Figure = **Made;
		const int32 Base = Built.Vertices.Num();
		Built.Vertices.Append(Figure.Points);
		Built.Normals.Append(Figure.Normals);
		Built.Colors.Append(Figure.Colours);
		Built.Triangles.Reserve(Built.Triangles.Num() + Figure.Triangles.Num());
		for (const int32 Corner : Figure.Triangles)
		{
			Built.Triangles.Add(Base + Corner);
		}
		OutFraming = Figure.Points;
		BattleStudio::LayPatch(Built);
		return true;
	}
	const bool bAsked = S.RunningModel == Model || S.Queue.ContainsByPredicate([&Model](const BattleStudio::FOrder& Each) { return Each.Model == Model; });
	if (!bAsked)
	{
		BattleStudio::FOrder Order;
		FString Why;
		if (!BattleStudio::OrderFor(S, Model, Kind, Tag, Order, Why))
		{
			BattleStudio::FFigureRef None = MakeShared<BattleStudio::FFigure, ESPMode::ThreadSafe>();
			None->Said = Why;
			S.Made.Add(Model, None);
			BattleStudio::Tell(Model, *None, false);
			return false;
		}
		if (BattleStudio::AtOnce())
		{
			const BattleStudio::FFigureRef Figure = BattleStudio::MakeFigure(Order);
			S.Made.Add(Model, Figure);
			BattleStudio::Tell(Model, *Figure, false);
			return Figure->bOk && StageBattleFigure(Model, Kind, Tag, Built, OutFraming);
		}
		S.Queue.Add(MoveTemp(Order));
	}
	// (his file is being read: his patch of ground and his sky now, framed as a man standing there, and he himself as he
	// comes, UpdateBattlePortraits)
	BattleStudio::LayPatch(Built);
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		OutFraming.Add(FVector((Corner & 1) != 0 ? 30.0 : -30.0, (Corner & 2) != 0 ? 32.0 : -32.0, (Corner & 4) != 0 ? 177.0 : 0.0));
	}
	return true;
}

void ACampaignMapActor::SetStudioBackdrop(UProceduralMeshComponent* Stage, bool bOn, double FeetZ)
{
	if (!Stage || (Stage != PortraitMesh && Stage != ShowMesh))
	{
		return;
	}
	const bool bShow = Stage == ShowMesh;
	TObjectPtr<UProceduralMeshComponent>& Backdrop = bShow ? ShowBackdrop : PortraitBackdrop;
	if (!bOn)
	{
		if (Backdrop)
		{
			Backdrop->SetVisibility(false);
		}
		return;
	}
	if (!Backdrop)
	{
		// (made the first time a battle figure stands on that stage, as the battle makes its meshes: a component of the
		// actor's own, registered at once, seen by nothing but that stage's camera and casting no shadow)
		UProceduralMeshComponent* Made = NewObject<UProceduralMeshComponent>(this, FName(bShow ? TEXT("ShowBackdrop") : TEXT("PortraitBackdrop")));
		Made->SetupAttachment(Root);
		Made->bUseAsyncCooking = false;
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCastShadow(false);
		Made->SetVisibleInSceneCaptureOnly(true);
		Made->RegisterComponent();
		FMiniatureMesh Sweep;
		BattleStudio::LayBackdrop(Sweep);
		Made->CreateMeshSection(0, Sweep.Vertices, Sweep.Triangles, Sweep.Normals, TArray<FVector2D>(), Sweep.Colors, TArray<FProcMeshTangent>(), false);
		Made->SetMaterial(0, StudioMaterial);
		if (USceneCaptureComponent2D* Camera = bShow ? ShowCamera.Get() : PortraitCamera.Get())
		{
			Camera->ShowOnlyComponents.Add(Made);
		}
		Backdrop = Made;
	}
	// (still while the showpiece turns: about the stage's own middle, his feet's height under it)
	Backdrop->SetRelativeLocation(Stage->GetRelativeLocation() + FVector(0.0, 0.0, FeetZ));
	Backdrop->SetVisibility(true);
}

void ACampaignMapActor::UpdateBattlePortraits()
{
	BattleStudio::FStudio& S = BattleStudio::Studio();
	const int32 Now = IsBattlePortraitStyle() ? 1 : 0;
	if (Now != BattlePortraitsWere)
	{
		if (BattlePortraitsWere >= 0)
		{
			// (turned on OPTIONS: every foot soldier's picture already taken is taken again, one model a frame, into the
			// same picture, so every card that shows it changes with it)
			for (const TMap<FString, TObjectPtr<UTextureRenderTarget2D>>* Kept : { &Portraits, &LargePortraits })
			{
				for (const TPair<FString, TObjectPtr<UTextureRenderTarget2D>>& Each : *Kept)
				{
					if (Each.Value && BattleStudio::IsFigure(Each.Key))
					{
						PortraitsToRetake.AddUnique(Each.Key);
					}
				}
			}
			if (BattleStudio::IsFigure(ShowModel))
			{
				PortraitsToRetake.AddUnique(ShowModel);
			}
			UE_LOG(LogTheater, Display, TEXT("Battle portraits: switched %s: %d foot soldiers' pictures to take again"), Now ? TEXT("ON") : TEXT("OFF"), PortraitsToRetake.Num());
		}
		BattlePortraitsWere = Now;
	}
	// A man made aside comes in: his pictures are taken again with him in them.
	if (S.bRunning && (!S.Running.IsValid() || S.Running.IsReady()))
	{
		BattleStudio::FFigureRef Figure = S.RunningInto.IsValid() ? *S.RunningInto : BattleStudio::FFigureRef();
		S.Running = TFuture<void>();
		S.RunningInto.Reset();
		if (!Figure.IsValid())
		{
			Figure = MakeShared<BattleStudio::FFigure, ESPMode::ThreadSafe>();
			Figure->Said = TEXT("nothing came back");
		}
		S.Made.Add(S.RunningModel, Figure);
		BattleStudio::Tell(S.RunningModel, *Figure, true);
		PortraitsToRetake.AddUnique(S.RunningModel);
		S.RunningModel.Reset();
		S.bRunning = false;
	}
	// The next one, one at a time (a file is ten megabytes and more of text).
	if (!S.bRunning && S.Queue.Num() > 0)
	{
		BattleStudio::FOrder Next = S.Queue[0];
		S.Queue.RemoveAt(0);
		S.RunningModel = Next.Model;
		S.bRunning = true;
		S.RunningInto = MakeShared<BattleStudio::FFigureRef, ESPMode::ThreadSafe>();
		S.Running = Async(EAsyncExecution::ThreadPool, [Order = MoveTemp(Next), Into = S.RunningInto]() { *Into = BattleStudio::MakeFigure(Order); });
	}
	if (PortraitsToRetake.Num() > 0)
	{
		const FString Model = PortraitsToRetake[0];
		PortraitsToRetake.RemoveAt(0);
		RetakePortrait(Model);
	}
}

void ACampaignMapActor::RetakePortrait(const FString& Model)
{
	for (const bool bLarge : { false, true })
	{
		const TObjectPtr<UTextureRenderTarget2D>* Kept = (bLarge ? LargePortraits : Portraits).Find(Model);
		UTextureRenderTarget2D* Picture = Kept ? Kept->Get() : nullptr;
		double Radius = 100.0;
		if (Picture && PortraitMesh && PortraitCamera && StageModel(Model, PortraitMesh, Radius))
		{
			// (the proofreader, 16 December 2026: a kept picture is cleared to what stands behind the figure now, as
			// GetPortrait clears a new one: his sky with the switch on, the studio's black with it turned off again)
			const FLinearColor Clear = PortraitBackdrop && PortraitBackdrop->IsVisible() ? BattleBackdropColour() : FLinearColor(0.03f, 0.028f, 0.024f, 1.0f);
			if (!Picture->ClearColor.Equals(Clear))
			{
				Picture->ClearColor = Clear;
				Picture->UpdateResourceImmediate(true);
			}
			ShootPortrait(Model, bLarge, Radius, Picture);
		}
	}
	if (!Model.IsEmpty() && ShowModel == Model)
	{
		ShowModel.Reset(); // (so that SetShowpiece stages it afresh)
		SetShowpiece(Model);
	}
}
